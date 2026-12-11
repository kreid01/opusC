#include "ui_canvas.h"
#include "resource_manager.h"
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>
#include <cmath>

namespace GameUI
{
    namespace
    {
        std::string clickedSceneId;
        std::string clickedElementId;
        std::string hoveredElementId;
        int draggingElement = -1;
        unsigned int nextElementId = 1;

        ImVec4 to_imgui(const glm::vec4 &color)
        {
            return ImVec4(color.r, color.g, color.b, color.a);
        }

        ImVec2 element_min(const UIElement &element, ImVec2 origin, ImVec2 size)
        {
            return ImVec2(origin.x + element.position.x * size.x,
                          origin.y + element.position.y * size.y);
        }

        ImVec2 element_max(const UIElement &element, ImVec2 origin, ImVec2 size)
        {
            const ImVec2 min = element_min(element, origin, size);
            return ImVec2(min.x + element.size.x * size.x, min.y + element.size.y * size.y);
        }

        bool point_in_element(const UIElement &element, ImVec2 origin, ImVec2 size, ImVec2 point)
        {
            const ImVec2 min = element_min(element, origin, size);
            const ImVec2 max = element_max(element, origin, size);
            return point.x >= min.x && point.x <= max.x && point.y >= min.y && point.y <= max.y;
        }

        std::vector<int> draw_order(const Scene &scene)
        {
            std::vector<int> order;
            order.reserve(scene.uiElements.size());
            for (int i = 0; i < static_cast<int>(scene.uiElements.size()); ++i)
                order.push_back(i);
            std::stable_sort(order.begin(), order.end(), [&](int left, int right)
                             { return scene.uiElements[left].zOrder < scene.uiElements[right].zOrder; });
            return order;
        }

        void draw_elements(const Scene &scene, ImDrawList *drawList, ImVec2 origin, ImVec2 size,
                           const std::string &selectedId = {}, const std::string &hoveredId = {},
                           bool editorPreview = false)
        {
            drawList->PushClipRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), true);
            for (const int index : draw_order(scene))
            {
                const UIElement &element = scene.uiElements[index];
                if (!element.visible)
                    continue;

                const ImVec2 min = element_min(element, origin, size);
                const ImVec2 max = element_max(element, origin, size);
                const bool hovered = element.id == hoveredId;
                if (element.type == UIElementType::Text)
                {
                    const float fontSize = std::max(8.0f, element.fontSize * size.y / 1080.0f);
                    const ImVec4 clipRect(min.x, min.y, max.x, max.y);
                    drawList->AddText(ImGui::GetFont(), fontSize, min,
                                      ImGui::ColorConvertFloat4ToU32(to_imgui(element.color)),
                                      element.text.c_str(), nullptr, std::max(0.0f, max.x - min.x),
                                      &clipRect);
                }
                else
                {
                    const auto texture = ResourceManager::Textures.find(element.assetId);
                    ImVec4 tint = to_imgui(element.color);
                    if (!element.enabled)
                        tint.w *= 0.5f;
                    if (hovered && element.clickable && element.enabled)
                    {
                        tint.x = std::min(1.0f, tint.x + 0.12f);
                        tint.y = std::min(1.0f, tint.y + 0.12f);
                        tint.z = std::min(1.0f, tint.z + 0.12f);
                    }
                    if (texture != ResourceManager::Textures.end())
                        drawList->AddImage(ImTextureRef((ImTextureID)(intptr_t)texture->second.ID), min, max,
                                           ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                                           ImGui::ColorConvertFloat4ToU32(tint));
                    else if (editorPreview)
                    {
                        drawList->AddRectFilled(min, max, IM_COL32(55, 55, 55, 255));
                        drawList->AddText(ImVec2(min.x + 4.0f, min.y + 4.0f),
                                          IM_COL32(170, 170, 170, 255), "Choose image");
                    }
                }

                if (editorPreview && element.id == selectedId)
                    drawList->AddRect(min, max, IM_COL32(255, 205, 70, 255), 0.0f, 0, 2.0f);
            }
            drawList->PopClipRect();
        }

        std::string unique_id(const Scene &scene, const char *prefix)
        {
            while (true)
            {
                const std::string id = std::string(prefix) + "_" + std::to_string(nextElementId++);
                const bool exists = std::any_of(scene.uiElements.begin(), scene.uiElements.end(),
                                                [&](const UIElement &element)
                                                { return element.id == id; });
                if (!exists)
                    return id;
            }
        }

        void add_element(Scene &scene, UIElementType type)
        {
            UIElement element;
            element.type = type;
            element.id = unique_id(scene, type == UIElementType::Image ? "image" : "text");
            element.name = type == UIElementType::Image ? "Image" : "Text";
            element.text = "Text";
            element.zOrder = static_cast<int>(scene.uiElements.size());
            scene.uiElements.push_back(std::move(element));
            scene.selectedUIElement = static_cast<int>(scene.uiElements.size()) - 1;
            scene.dirty = true;
        }
    }

    bool process_input(Scene &scene, ImVec2 origin, ImVec2 size, bool interactive)
    {
        if (clickedSceneId != scene.fileName)
        {
            clickedSceneId = scene.fileName;
            clickedElementId.clear();
        }
        else
        {
            clickedElementId.clear();
        }
        hoveredElementId.clear();
        if (!interactive || size.x <= 0.0f || size.y <= 0.0f)
            return false;

        const ImVec2 mouse = ImGui::GetMousePos();
        const std::vector<int> order = draw_order(scene);
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const UIElement &element = scene.uiElements[*it];
            if (element.type != UIElementType::Image || !element.clickable || !element.visible || !element.enabled ||
                !point_in_element(element, origin, size, mouse))
                continue;
            hoveredElementId = element.id;
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                clickedElementId = element.id;
                return true;
            }
            break;
        }
        return false;
    }

    void render_runtime(const Scene &scene, ImVec2 origin, ImVec2 size)
    {
        draw_elements(scene, ImGui::GetWindowDrawList(), origin, size, {}, hoveredElementId, false);
    }

    bool was_clicked(const std::string &elementId)
    {
        return !elementId.empty() && clickedElementId == elementId;
    }

    void draw_editor(Scene &scene, const std::vector<AssetEntry> &assets)
    {
        if (!ImGui::Begin("UI Editor"))
        {
            ImGui::End();
            return;
        }

        if (ImGui::Button("+ Text"))
            add_element(scene, UIElementType::Text);
        ImGui::SameLine();
        if (ImGui::Button("+ Image"))
            add_element(scene, UIElementType::Image);

        const float sidebarWidth = std::clamp(ImGui::GetContentRegionAvail().x * 0.30f, 200.0f, 310.0f);
        if (ImGui::BeginChild("UIElementProperties", ImVec2(sidebarWidth, 0.0f), ImGuiChildFlags_Borders))
        {
            ImGui::TextUnformatted("Elements");
            for (int index = 0; index < static_cast<int>(scene.uiElements.size()); ++index)
            {
                ImGui::PushID(scene.uiElements[index].id.c_str());
                UIElement &element = scene.uiElements[index];
                const std::string listLabel = element.name + " (" + ui_element_type_name(element.type) + ")";
                bool deleteElement = false;
                if (ImGui::BeginTable("UIElementRow", 2, ImGuiTableFlags_SizingStretchProp))
                {
                    ImGui::TableSetupColumn("Element", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("Delete", ImGuiTableColumnFlags_WidthFixed, 28.0f);
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    if (ImGui::Selectable(listLabel.c_str(), scene.selectedUIElement == index))
                        scene.selectedUIElement = index;
                    ImGui::TableSetColumnIndex(1);
                    ImGui::SetNextItemWidth(-1.0f);
                    deleteElement = ImGui::SmallButton("X");
                    ImGui::EndTable();
                }
                if (deleteElement)
                {
                    scene.uiElements.erase(scene.uiElements.begin() + index);
                    if (scene.selectedUIElement == index)
                        scene.selectedUIElement = -1;
                    else if (scene.selectedUIElement > index)
                        --scene.selectedUIElement;
                    draggingElement = -1;
                    scene.dirty = true;
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }

            if (scene.selectedUIElement >= 0 && scene.selectedUIElement < static_cast<int>(scene.uiElements.size()))
            {
                UIElement &element = scene.uiElements[scene.selectedUIElement];
                ImGui::SeparatorText("Properties");
                if (ImGui::InputText("Name", &element.name))
                    scene.dirty = true;
                ImGui::TextDisabled("ID: %s", element.id.c_str());
                if (element.type == UIElementType::Text)
                {
                    if (ImGui::InputText("Text", &element.text))
                        scene.dirty = true;
                    if (ImGui::ColorEdit4("Text Color", &element.textColor.x))
                        scene.dirty = true;
                    if (ImGui::InputFloat("Font Size", &element.fontSize, 1.0f, 4.0f, "%.0f"))
                    {
                        element.fontSize = std::clamp(element.fontSize, 8.0f, 160.0f);
                        scene.dirty = true;
                    }
                }
                if (element.type == UIElementType::Image)
                {
                    const auto current = std::find_if(assets.begin(), assets.end(),
                                                      [&](const AssetEntry &asset)
                                                      { return asset.id == element.assetId; });
                    const char *preview = current == assets.end() ? "Select image" : current->name.c_str();
                    if (ImGui::BeginCombo("Image", preview))
                    {
                        for (const AssetEntry &asset : assets)
                        {
                            if (asset.type != "sprite" || !asset.loaded)
                                continue;
                            if (ImGui::Selectable(asset.name.c_str(), asset.id == element.assetId))
                            {
                                element.assetId = asset.id;
                                scene.dirty = true;
                            }
                        }
                        ImGui::EndCombo();
                    }
                    if (ImGui::ColorEdit4("Tint", &element.color.x))
                        scene.dirty = true;
                    if (ImGui::Checkbox("Enabled", &element.enabled))
                        scene.dirty = true;
                    if (ImGui::Checkbox("Clickable", &element.clickable))
                        scene.dirty = true;
                }

                ImGui::TextUnformatted("Position (normalized)");
                if (ImGui::InputFloat2("##UIPosition", &element.position.x))
                {
                    element.position = glm::clamp(element.position, glm::vec2(-1.0f), glm::vec2(1.0f));
                    scene.dirty = true;
                }
                ImGui::TextUnformatted("Size (normalized)");
                if (ImGui::InputFloat2("##UISize", &element.size.x))
                {
                    element.size = glm::clamp(element.size, glm::vec2(0.01f), glm::vec2(2.0f));
                    scene.dirty = true;
                }
                if (ImGui::InputInt("Z Order", &element.zOrder))
                    scene.dirty = true;
                if (ImGui::Checkbox("Visible", &element.visible))
                    scene.dirty = true;
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();
        if (ImGui::BeginChild("UICanvasPreview", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
        {
            ImGui::TextDisabled("16:9 canvas · drag elements to position them");
            ImVec2 available = ImGui::GetContentRegionAvail();
            available.y = std::max(80.0f, available.y);
            const float scale = std::min(available.x / 16.0f, available.y / 9.0f);
            const ImVec2 canvasSize(16.0f * scale, 9.0f * scale);
            const ImVec2 canvasOrigin(ImGui::GetCursorScreenPos().x + (available.x - canvasSize.x) * 0.5f,
                                      ImGui::GetCursorScreenPos().y + (available.y - canvasSize.y) * 0.5f);
            ImGui::SetCursorScreenPos(canvasOrigin);
            ImGui::InvisibleButton("UICanvasSurface", canvasSize);
            const bool canvasHovered = ImGui::IsItemHovered();
            ImDrawList *drawList = ImGui::GetWindowDrawList();
            drawList->AddRectFilled(canvasOrigin, ImVec2(canvasOrigin.x + canvasSize.x, canvasOrigin.y + canvasSize.y),
                                    IM_COL32(24, 24, 24, 255));
            draw_elements(scene, drawList, canvasOrigin, canvasSize,
                          scene.selectedUIElement >= 0 && scene.selectedUIElement < static_cast<int>(scene.uiElements.size())
                              ? scene.uiElements[scene.selectedUIElement].id
                              : std::string{},
                          {}, true);
            drawList->AddRect(canvasOrigin, ImVec2(canvasOrigin.x + canvasSize.x, canvasOrigin.y + canvasSize.y),
                              IM_COL32(150, 150, 150, 255));

            if (canvasHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                const ImVec2 mouse = ImGui::GetMousePos();
                scene.selectedUIElement = -1;
                const std::vector<int> order = draw_order(scene);
                for (auto it = order.rbegin(); it != order.rend(); ++it)
                {
                    const UIElement &element = scene.uiElements[*it];
                    if (element.visible && point_in_element(element, canvasOrigin, canvasSize, mouse))
                    {
                        scene.selectedUIElement = *it;
                        draggingElement = *it;
                        break;
                    }
                }
            }
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
                draggingElement = -1;
            if (canvasHovered && draggingElement >= 0 && draggingElement < static_cast<int>(scene.uiElements.size()) &&
                ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                UIElement &element = scene.uiElements[draggingElement];
                element.position += glm::vec2(ImGui::GetIO().MouseDelta.x / canvasSize.x,
                                              ImGui::GetIO().MouseDelta.y / canvasSize.y);
                scene.dirty = true;
            }
        }
        ImGui::EndChild();
        ImGui::End();
    }
}
