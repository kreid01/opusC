#include <glad/glad.h>
#include "editor_ui.h"
#include "maker3d.h"
#include "maker2d.h"
#include "scenes.h"
#include "mode.h"
#include "object.h"
#include "resource_manager.h"
#include "input_handler.h"
#include "logger.h"
#include "json.h"
#include "script_runtime.h"
#include "prefab.h"
#include "sprite_sheet_editor.h"
#include "ui_canvas.h"
#include "vfx_editor.h"
#include "vfx_library.h"
#include "attack_library.h"
#include "attack_editor.h"
#include "../ecs/preview_runtime.h"
#include "../ecs/components.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

extern float deltaTime;
extern GLFWwindow *window;
extern bool started;
extern GLuint gameFBO;
extern GLuint gameTexture;
extern std::vector<AssetEntry> assets;
std::filesystem::path project_root_dir();
void start();
void clear();
void update_game_fbo(int width, int height);

namespace EditorUI
{
    namespace
    {
        Modes::Mode mode = Modes::Mode::Maker3D;
        VFX::Editor vfxEditor;
        Attacks::Editor attackEditor;
        enum class PreviewState { Editing, Playing, Paused };
        PreviewState previewState = PreviewState::Editing;

        struct SceneObjectDragPayload
        {
            int sceneIndex;
            int objectIndex;
        };

        std::string asset_name_for_id(const std::string &id)
        {
            for (const AssetEntry &asset : assets)
                if (asset.id == id)
                    return asset.name;
            return id;
        }
    }

void transform_tool_button(const char *id, const char *tooltip, MakerTransformTool tool,
                           MakerTransformTool &activeTool, int icon)
{
    const bool selected = activeTool == tool;
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(30.0f, 26.0f));
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImU32 background = ImGui::GetColorU32(selected ? ImGuiCol_ButtonActive : ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered
                                                                                                          : ImGuiCol_Button);
    draw->AddRectFilled(min, max, background, 4.0f);

    const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
    const ImU32 red = IM_COL32(235, 85, 85, 255);
    const ImU32 green = IM_COL32(100, 220, 120, 255);
    const ImU32 blue = IM_COL32(90, 145, 255, 255);
    const ImU32 foreground = ImGui::GetColorU32(ImGuiCol_Text);
    if (icon == 0)
    {
        auto arrow = [&](ImVec2 end, ImU32 color)
        {
            const float dx = end.x - center.x;
            const float dy = end.y - center.y;
            const float length = std::sqrt(dx * dx + dy * dy);
            const ImVec2 perpendicular(-dy / length * 3.0f, dx / length * 3.0f);
            const ImVec2 base(end.x - dx / length * 5.0f, end.y - dy / length * 5.0f);
            draw->AddLine(center, base, color, 2.0f);
            draw->AddTriangleFilled(end,
                                    ImVec2(base.x + perpendicular.x, base.y + perpendicular.y),
                                    ImVec2(base.x - perpendicular.x, base.y - perpendicular.y), color);
        };
        arrow(ImVec2(max.x - 4.0f, center.y), red);
        arrow(ImVec2(center.x, min.y + 4.0f), green);
        arrow(ImVec2(min.x + 6.0f, max.y - 5.0f), blue);
    }
    else if (icon == 1)
    {
        draw->AddCircle(center, 7.0f, foreground, 24, 2.0f);
        draw->AddTriangleFilled(ImVec2(center.x + 6.0f, center.y - 6.0f),
                                ImVec2(center.x + 10.0f, center.y - 5.0f),
                                ImVec2(center.x + 8.0f, center.y - 1.0f), foreground);
    }
    else
    {
        draw->AddRect(ImVec2(center.x - 5.0f, center.y - 5.0f),
                      ImVec2(center.x + 5.0f, center.y + 5.0f), foreground, 1.0f, 0, 2.0f);
        draw->AddLine(ImVec2(min.x + 5.0f, min.y + 5.0f), ImVec2(center.x - 4.0f, center.y - 4.0f), foreground, 1.5f);
        draw->AddLine(ImVec2(max.x - 5.0f, max.y - 5.0f), ImVec2(center.x + 4.0f, center.y + 4.0f), foreground, 1.5f);
    }

    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tooltip);
    if (clicked)
        activeTool = tool;
}

bool preview_button(const char *id, const char *tooltip, bool selected, int icon)
{
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(30.0f, 26.0f));
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImU32 background = ImGui::GetColorU32(selected                 ? ImGuiCol_ButtonActive
                                                : ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered
                                                                         : ImGuiCol_Button);
    const ImU32 foreground = ImGui::GetColorU32(ImGuiCol_Text);
    draw->AddRectFilled(min, max, background, 4.0f);
    const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);

    if (icon == 0)
    {
        draw->AddTriangleFilled(ImVec2(center.x - 4.0f, center.y - 7.0f),
                                ImVec2(center.x - 4.0f, center.y + 7.0f),
                                ImVec2(center.x + 7.0f, center.y), foreground);
    }
    else if (icon == 1)
    {
        draw->AddRectFilled(ImVec2(center.x - 6.0f, center.y - 7.0f),
                            ImVec2(center.x - 2.0f, center.y + 7.0f), foreground, 1.0f);
        draw->AddRectFilled(ImVec2(center.x + 2.0f, center.y - 7.0f),
                            ImVec2(center.x + 6.0f, center.y + 7.0f), foreground, 1.0f);
    }
    else
    {
        draw->PathArcTo(center, 7.0f, 0.65f, 5.55f, 24);
        draw->PathStroke(foreground, ImDrawFlags_None, 2.0f);
        draw->AddTriangleFilled(ImVec2(center.x + 7.5f, center.y - 4.0f),
                                ImVec2(center.x + 2.0f, center.y - 5.0f),
                                ImVec2(center.x + 6.0f, center.y + 1.0f), foreground);
    }

    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tooltip);
    return clicked;
}

bool draw_vfx_preset_combo(const char *label, std::string &selectedPreset, const VFX::Library &library)
{
    bool changed = false;
    const char *preview = selectedPreset.empty() ? "None" : selectedPreset.c_str();
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##VFXPreset", preview))
    {
        if (ImGui::Selectable("None", selectedPreset.empty()))
        {
            selectedPreset.clear();
            changed = true;
        }
        for (const auto &[name, preset] : library.presets())
        {
            (void)preset;
            const bool selected = selectedPreset == name;
            if (ImGui::Selectable(name.c_str(), selected))
            {
                selectedPreset = name;
                changed = true;
            }
            if (selected)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::PopID();
    return changed;
}

bool draw_attack_assignments(GameObject &object, const Attacks::Library &library)
{
    std::string preview;
    for (const std::string &attackId : object.attackIds)
    {
        if (!preview.empty())
            preview += ", ";
        preview += attackId;
    }
    if (preview.empty())
        preview = "None";

    bool changed = false;
    ImGui::TextUnformatted("Assigned Attacks");
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##AssignedAttacks", preview.c_str()))
    {
        for (const auto &[name, definition] : library.items())
        {
            (void)definition;
            const auto found = std::find(object.attackIds.begin(), object.attackIds.end(), name);
            const bool selected = found != object.attackIds.end();
            if (ImGui::Selectable(name.c_str(), selected, ImGuiSelectableFlags_NoAutoClosePopups))
            {
                if (selected)
                    object.attackIds.erase(found);
                else
                    object.attackIds.push_back(name);
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool draw_object_properties(Scene &scene, int objectIndex, Modes::Mode currentMode,
                            const VFX::Library &vfxLibrary,
                            const Attacks::Library &attackLibrary)
{
    GameObject &object = *scene.objects[objectIndex];
    bool changed = false;
    const GameObject *parent = Prefabs::find_object(scene, object.parentId);
    const std::string parentName = parent == nullptr
                                       ? "None"
                                       : (parent->name.empty() ? asset_name_for_id(parent->assetId) : parent->name);
    if (ImGui::BeginCombo("Parent", parentName.c_str()))
    {
        if (ImGui::Selectable("None", object.parentId.empty()))
        {
            object.parentId.clear();
            changed = true;
        }
        for (int candidateIndex = 0; candidateIndex < static_cast<int>(scene.objects.size()); ++candidateIndex)
        {
            const GameObject &candidate = *scene.objects[candidateIndex];
            if (!Prefabs::can_set_parent(scene, object, candidate))
                continue;

            const std::string candidateName = candidate.name.empty()
                                                  ? asset_name_for_id(candidate.assetId)
                                                  : candidate.name;
            ImGui::PushID(candidateIndex);
            if (ImGui::Selectable(candidateName.c_str(), object.parentId == candidate.objectId))
            {
                object.parentId = candidate.objectId;
                changed = true;
            }
            if (object.parentId == candidate.objectId)
                ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    parent = Prefabs::find_object(scene, object.parentId);
    const GameObject effective = Prefabs::resolved_properties(scene, object);
    const bool hasParent = parent != nullptr;

    if (hasParent)
    {
        if (ImGui::Checkbox("Override Appearance", &object.overrideAppearance))
        {
            changed = true;
            if (object.overrideAppearance)
            {
                object.assetId = effective.assetId;
                object.texture = effective.texture;
                object.colour = effective.colour;
                object.flipped = effective.flipped;
                object.spriteUV = effective.spriteUV;
                object.useSpriteUV = effective.useSpriteUV;
                object.spriteAnimated = effective.spriteAnimated;
                object.animationFrameWidth = effective.animationFrameWidth;
                object.animationFrameHeight = effective.animationFrameHeight;
                object.animationFrameRects = effective.animationFrameRects;
                object.animationClips = effective.animationClips;
                object.currentAnimation = effective.currentAnimation;
                object.animationFrameCount = effective.animationFrameCount;
                object.animationStartFrame = effective.animationStartFrame;
                object.animationColumns = effective.animationColumns;
                object.animationMargin = effective.animationMargin;
                object.animationSpacing = effective.animationSpacing;
                object.animationFPS = effective.animationFPS;
                object.animationLoop = effective.animationLoop;
                object.animationElapsed = effective.animationElapsed;
            }
        }
    }
    if (hasParent && !object.overrideAppearance)
    {
        ImGui::TextDisabled("Appearance inherited from %s", parentName.c_str());
    }
    else
    {
        if (currentMode == Modes::Mode::Maker2D)
        {
            const auto currentAsset = std::find_if(assets.begin(), assets.end(),
                                                   [&](const AssetEntry &asset)
                                                   { return asset.id == object.texture && asset.type == "sprite"; });
            const char *previewName = currentAsset == assets.end() ? "No image assigned" : currentAsset->name.c_str();
            if (ImGui::BeginCombo("PNG", previewName))
            {
                for (const AssetEntry &asset : assets)
                {
                    if (asset.type != "sprite" || !asset.loaded)
                        continue;

                    const bool selected = object.texture == asset.id;
                    if (ImGui::Selectable(asset.name.c_str(), selected))
                    {
                        object.texture = asset.id;
                        object.assetId = asset.id;
                        changed = true;
                    }
                    if (selected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            if (!object.animationClips.empty())
            {
                const auto activeClip = std::find_if(object.animationClips.begin(), object.animationClips.end(),
                                                     [&](const SpriteAnimationClip &clip)
                                                     { return clip.name == object.currentAnimation; });
                const char *activeName = activeClip == object.animationClips.end()
                                             ? object.animationClips.front().name.c_str()
                                             : activeClip->name.c_str();
                if (ImGui::BeginCombo("Animation", activeName))
                {
                    bool removedClip = false;
                    for (std::size_t clipIndex = 0; clipIndex < object.animationClips.size(); ++clipIndex)
                    {
                        const SpriteAnimationClip &clip = object.animationClips[clipIndex];
                        const bool selected = object.currentAnimation == clip.name;
                        if (ImGui::Selectable(clip.name.c_str(), selected))
                        {
                            object.currentAnimation = clip.name;
                            object.animationElapsed = 0.0f;
                            object.spriteAnimated = true;
                            changed = true;
                        }
                        if (selected)
                            ImGui::SetItemDefaultFocus();
                        ImGui::PushID(static_cast<int>(clipIndex));
                        if (ImGui::BeginPopupContextItem("AnimationClipContext"))
                        {
                            if (ImGui::MenuItem("Delete animation"))
                            {
                                const bool deletingCurrent = object.currentAnimation == clip.name;
                                object.animationClips.erase(object.animationClips.begin() +
                                                            static_cast<std::ptrdiff_t>(clipIndex));
                                if (deletingCurrent)
                                    object.currentAnimation = object.animationClips.empty()
                                                                  ? std::string{}
                                                                  : object.animationClips.front().name;
                                object.animationElapsed = 0.0f;
                                object.spriteAnimated = !object.animationClips.empty();
                                changed = true;
                                removedClip = true;
                            }
                            ImGui::EndPopup();
                        }
                        ImGui::PopID();
                        if (removedClip)
                            break;
                    }
                    ImGui::EndCombo();
                }
            }
        }
        else if (ImGui::BeginCombo("Model", asset_name_for_id(object.assetId).c_str()))
        {
            for (const AssetEntry &asset : assets)
            {
                if (asset.type != "model" || !asset.loaded)
                    continue;
                const bool selected = object.assetId == asset.id;
                if (ImGui::Selectable(asset.name.c_str(), selected))
                {
                    object.assetId = asset.id;
                    changed = true;
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        changed |= ImGui::ColorEdit4("Tint", &object.colour.x);
        changed |= ImGui::Checkbox("Flip X", &object.flipped);
    }

    if (hasParent)
    {
        if (ImGui::Checkbox("Override Physics", &object.overridePhysics))
        {
            changed = true;
            if (object.overridePhysics)
            {
                object.hitbox = effective.hitbox;
                object.showhitbox = effective.showhitbox;
                object.rigidBody = effective.rigidBody;
                object.gravity = effective.gravity;
            }
        }
    }
    if (hasParent && !object.overridePhysics)
    {
        ImGui::TextDisabled("Physics inherited from %s", parentName.c_str());
    }
    else
    {
        ImGui::TextUnformatted("Hitbox");
        ImGui::SetNextItemWidth(-1.0f);
        changed |= ImGui::InputFloat4("##Hitbox", &object.hitbox.x);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Local XYZ offset and size multiplier; 0.5 matches the object's scale.");
        changed |= ImGui::Checkbox("Show Hitbox", &object.showhitbox);
        changed |= ImGui::Checkbox("Rigid Body", &object.rigidBody);
        changed |= ImGui::Checkbox("Gravity", &object.gravity);
    }

    if (hasParent && ImGui::Checkbox("Override Health", &object.overrideHealth))
    {
        changed = true;
        if (object.overrideHealth)
        {
            object.health = effective.health;
            object.hitVfxPreset = effective.hitVfxPreset;
            object.deathVfxPreset = effective.deathVfxPreset;
        }
    }
    if (hasParent && !object.overrideHealth)
    {
        ImGui::TextDisabled("Health inherited from %s", parentName.c_str());
    }
    else
    {
        ImGui::TextUnformatted("Health");
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::InputFloat("##Health", &object.health, 1.0f, 5.0f, "%.1f"))
        {
            object.health = std::max(0.0f, object.health);
            changed = true;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Starting health. Set above zero to make this object damageable.");
        if (draw_vfx_preset_combo("VFX on Hit", object.hitVfxPreset, vfxLibrary))
            changed = true;
        if (draw_vfx_preset_combo("VFX on Death", object.deathVfxPreset, vfxLibrary))
            changed = true;
    }

    if (hasParent && ImGui::Checkbox("Override Attacks", &object.overrideAttacks))
    {
        changed = true;
        if (object.overrideAttacks)
            object.attackIds = effective.attackIds;
    }
    if (hasParent && !object.overrideAttacks)
        ImGui::TextDisabled("Attacks inherited from %s", parentName.c_str());
    else if (draw_attack_assignments(object, attackLibrary))
        changed = true;

    ImGui::TextUnformatted("Script");
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputText("##Script", &object.scriptName))
        changed = true;
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
    ImGui::TextWrapped("Effective script: %s",
                       Prefabs::resolved_script_name(scene, object).c_str());
    ImGui::PopStyleColor();

    if (currentMode == Modes::Mode::Maker2D)
    {
        ImGui::TextUnformatted("Scale");
        ImGui::SetNextItemWidth(-1.0f);
        changed |= ImGui::InputFloat2("##Scale", &object._scale.x);
        ImGui::TextUnformatted("Position");
        ImGui::SetNextItemWidth(-1.0f);
        changed |= ImGui::InputFloat2("##Position", &object._position.x);
        ImGui::TextUnformatted("Rotation");
        ImGui::SetNextItemWidth(-1.0f);
        changed |= ImGui::InputFloat("##Rotation", &object.rotate);
    }
    else
    {
        ImGui::TextUnformatted("Scale");
        ImGui::SetNextItemWidth(-1.0f);
        changed |= ImGui::InputFloat3("##Scale", &object._scale.x);
        ImGui::TextUnformatted("Position");
        ImGui::SetNextItemWidth(-1.0f);
        changed |= ImGui::InputFloat3("##Position", &object._position.x);
        if (currentMode == Modes::Mode::Maker3D)
        {
            ImGui::TextUnformatted("Rotation");
            ImGui::SetNextItemWidth(-1.0f);
            changed |= ImGui::InputFloat3("##Rotation", &object.rotation3D.x);
        }
    }

    const auto texture = ResourceManager::Textures.find(effective.texture);
    if (texture != ResourceManager::Textures.end())
        ImGui::Image((ImTextureID)(intptr_t)texture->second.ID, ImVec2(128, 128));
    return changed;
}

void draw_imgui()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();
}

void draw(Maker3D &maker3d, Maker2D &maker2d, Scenes &scenes,
          ECS::PreviewRuntime &runtime, VFX::Library &vfxLibrary,
          Attacks::Library &attackLibrary)
{
    static SpriteSheetEditor spriteSheetEditor;
    enum class RenameTarget
    {
        None,
        Scene,
        Object
    };
    static RenameTarget renameTarget = RenameTarget::None;
    static int renameSceneIndex = -1;
    static int renameObjectIndex = -1;
    static std::string renameBuffer;
    static bool focusRenameInput = false;
    bool openRenameModal = false;
    maker3d.set_scene(&scenes.current());
    maker2d.set_scene(&scenes.current());
    MakerScene *activeMaker = mode == Modes::Mode::Maker3D
                                  ? static_cast<MakerScene *>(&maker3d)
                                  : static_cast<MakerScene *>(&maker2d);

    if (mode != Modes::Mode::Maker3D)
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        maker3d.mouseInitialized = false;
    }

    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    const ImGuiID dockspaceId = ImGui::DockSpaceOverViewport(
        0, viewport, ImGuiDockNodeFlags_PassthruCentralNode);

    ImGuiDockNode *rootNode = ImGui::DockBuilderGetNode(dockspaceId);
    if (rootNode != nullptr && !rootNode->IsSplitNode() && rootNode->Windows.Size == 0)
    {
        ImGui::DockBuilderRemoveNode(dockspaceId);
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodePos(dockspaceId, viewport->WorkPos);
        ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

        ImGuiID centerRightId = 0;
        ImGuiID sideId = 0;
        ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.22f, &sideId, &centerRightId);

        ImGuiID centerId = 0;
        ImGuiID browserId = 0;
        ImGui::DockBuilderSplitNode(centerRightId, ImGuiDir_Right, 0.23f, &browserId, &centerId);

        ImGuiID viewportId = 0;
        ImGuiID logsId = 0;
        ImGui::DockBuilderSplitNode(centerId, ImGuiDir_Down, 0.22f, &logsId, &viewportId);

        ImGui::DockBuilderDockWindow("Side Panel", sideId);
        ImGui::DockBuilderDockWindow("Viewport", viewportId);
        ImGui::DockBuilderDockWindow("Sprite Sheet", viewportId);
        ImGui::DockBuilderDockWindow("VFX Editor", viewportId);
        ImGui::DockBuilderDockWindow("Attack Editor", viewportId);
        ImGui::DockBuilderDockWindow("UI Editor", viewportId);
        ImGui::DockBuilderDockWindow("Content Browser", browserId);
        ImGui::DockBuilderDockWindow("Logs", logsId);
        ImGui::DockBuilderFinish(dockspaceId);
    }

    if (ImGui::Begin("Side Panel"))
    {
        ImGui::BeginDisabled(previewState != PreviewState::Editing);
        if (ImGui::CollapsingHeader("Modes"))
        {
            if (ImGui::Button("3D Maker", ImVec2(-1, 0)))
            {
                mode = Modes::Mode::Maker3D;
                maker3d.mouseInitialized = false;
                start();
            }
            if (ImGui::Button("2D Maker", ImVec2(-1, 0)))
            {
                mode = Modes::Mode::Maker2D;
                start();
            }
        }
        ImGui::EndDisabled();

        ImGui::BeginDisabled(previewState != PreviewState::Editing);
        if (ImGui::CollapsingHeader("Scenes", ImGuiTreeNodeFlags_DefaultOpen))
        {
            for (std::size_t sceneIndex = 0; sceneIndex < scenes.size(); ++sceneIndex)
            {
                ImGui::PushID(static_cast<int>(sceneIndex));
                Scene &scene = scenes.at(sceneIndex);
                const bool sceneSelected = scenes.selected_index() == static_cast<int>(sceneIndex);
                const ImGuiTreeNodeFlags sceneFlags = ImGuiTreeNodeFlags_OpenOnArrow |
                                                      ImGuiTreeNodeFlags_OpenOnDoubleClick |
                                                      (sceneSelected ? ImGuiTreeNodeFlags_Selected | ImGuiTreeNodeFlags_DefaultOpen : 0);
                const bool sceneOpen = ImGui::TreeNodeEx("##SceneNode", sceneFlags, "%s",
                                                         scene.name.c_str());
                if (ImGui::BeginPopupContextItem("SceneContextMenu"))
                {
                    if (ImGui::MenuItem("Rename"))
                    {
                        renameTarget = RenameTarget::Scene;
                        renameSceneIndex = static_cast<int>(sceneIndex);
                        renameObjectIndex = -1;
                        renameBuffer = scene.name;
                        focusRenameInput = true;
                        openRenameModal = true;
                    }
                    ImGui::EndPopup();
                }
                if (ImGui::IsItemClicked())
                {
                    scenes.select(sceneIndex);
                    maker3d.set_scene(&scenes.current());
                    maker2d.set_scene(&scenes.current());
                }
                ImGui::SameLine(0.0f, 6.0f);
                const bool deleteScene = ImGui::SmallButton("X");
                if (deleteScene)
                {
                    if (sceneOpen)
                        ImGui::TreePop();
                    scenes.delete_scene(sceneIndex);
                    maker3d.set_scene(&scenes.current());
                    maker2d.set_scene(&scenes.current());
                    ImGui::PopID();
                    break;
                }

                if (sceneOpen)
                {
                    if (ImGui::TreeNodeEx("Scene Hierarchy", ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        if (scene.objects.empty())
                        {
                            ImGui::TextDisabled("No objects in this scene.");
                        }
                        else
                        {
                            int reorderFrom = -1;
                            int reorderTo = -1;
                            for (int objectIndex = 0; objectIndex < static_cast<int>(scene.objects.size()); ++objectIndex)
                            {
                                ImGui::PushID(objectIndex);
                                GameObject &object = *scene.objects[objectIndex];
                                const std::string objectName = object.name.empty()
                                                                   ? asset_name_for_id(object.assetId)
                                                                   : object.name;
                                const ImGuiTreeNodeFlags objectFlags = ImGuiTreeNodeFlags_OpenOnArrow |
                                                                       ImGuiTreeNodeFlags_OpenOnDoubleClick |
                                                                       (scene.selectedObject == objectIndex
                                                                            ? ImGuiTreeNodeFlags_Selected | ImGuiTreeNodeFlags_DefaultOpen
                                                                            : 0);
                                const bool objectOpen = ImGui::TreeNodeEx("##ObjectNode", objectFlags,
                                                                          "%s", objectName.c_str());
                                if (ImGui::BeginPopupContextItem("ObjectContextMenu"))
                                {
                                    if (ImGui::MenuItem("Rename"))
                                    {
                                        renameTarget = RenameTarget::Object;
                                        renameSceneIndex = static_cast<int>(sceneIndex);
                                        renameObjectIndex = objectIndex;
                                        renameBuffer = objectName;
                                        focusRenameInput = true;
                                        openRenameModal = true;
                                    }
                                    ImGui::EndPopup();
                                }
                                if (ImGui::IsItemClicked())
                                {
                                    scenes.select(sceneIndex);
                                    maker3d.set_scene(&scenes.current());
                                    maker2d.set_scene(&scenes.current());
                                    scene.selectedObject = objectIndex;
                                }
                                if (ImGui::BeginDragDropSource())
                                {
                                    const SceneObjectDragPayload payload{static_cast<int>(sceneIndex), objectIndex};
                                    ImGui::SetDragDropPayload("SCENE_OBJECT", &payload, sizeof(payload));
                                    ImGui::TextUnformatted(objectName.c_str());
                                    ImGui::EndDragDropSource();
                                }
                                if (ImGui::BeginDragDropTarget())
                                {
                                    if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("SCENE_OBJECT"))
                                    {
                                        const auto *dragged = static_cast<const SceneObjectDragPayload *>(payload->Data);
                                        if (dragged->sceneIndex == static_cast<int>(sceneIndex))
                                        {
                                            reorderFrom = dragged->objectIndex;
                                            reorderTo = objectIndex;
                                        }
                                    }
                                    ImGui::EndDragDropTarget();
                                }
                                ImGui::SameLine(0.0f, 6.0f);
                                const bool deleteObject = ImGui::SmallButton("X");
                                if (deleteObject)
                                {
                                    if (objectOpen)
                                        ImGui::TreePop();
                                    scenes.select(sceneIndex);
                                    maker3d.set_scene(&scenes.current());
                                    maker2d.set_scene(&scenes.current());
                                    activeMaker->delete_game_object(objectIndex);
                                    ImGui::PopID();
                                    break;
                                }

                                if (objectOpen)
                                {
                                    if (draw_object_properties(scene, objectIndex, mode, vfxLibrary, attackLibrary))
                                        scene.dirty = true;
                                    ImGui::TreePop();
                                }
                                ImGui::PopID();
                            }

                            if (reorderFrom >= 0 && reorderTo >= 0 && reorderFrom != reorderTo &&
                                reorderFrom < static_cast<int>(scene.objects.size()) &&
                                reorderTo < static_cast<int>(scene.objects.size()))
                            {
                                const int selected = scene.selectedObject;
                                auto movedObject = std::move(scene.objects[reorderFrom]);
                                scene.objects.erase(scene.objects.begin() + reorderFrom);
                                scene.objects.insert(scene.objects.begin() + reorderTo, std::move(movedObject));

                                if (selected == reorderFrom)
                                    scene.selectedObject = reorderTo;
                                else if (reorderFrom < selected && selected <= reorderTo)
                                    scene.selectedObject = selected - 1;
                                else if (reorderTo <= selected && selected < reorderFrom)
                                    scene.selectedObject = selected + 1;
                                scene.dirty = true;
                            }
                        }

                        if (sceneIndex == static_cast<std::size_t>(scenes.selected_index()) &&
                            ImGui::Button("+ Add Object", ImVec2(-1, 0)))
                        {
                            if (mode == Modes::Mode::Maker3D)
                            {
                                maker3d.add_model_instance("cube", glm::vec3(0.0f));
                                maker3d.objects().back()->name = "Cube";
                                Logger::log("Added Cube to scene: " + scene.name);
                            }
                            else
                            {
                                const auto sprite = std::find_if(assets.begin(), assets.end(),
                                                                 [](const AssetEntry &asset)
                                                                 { return asset.type == "sprite" && asset.loaded; });
                                if (sprite != assets.end())
                                {
                                    maker2d.add_sprite(sprite->id, maker2d.cameraPosition);
                                    maker2d.objects().back()->name = sprite->name;
                                    Logger::log("Added sprite to scene: " + sprite->name);
                                }
                                else
                                {
                                    const glm::vec2 center = maker2d.cameraPosition;
                                    auto emptySprite = std::make_unique<GameObject>(
                                        glm::vec3(100.0f, 100.0f, 0.0f),
                                        glm::vec3(center.x - 50.0f, center.y - 50.0f, 0.0f));
                                    emptySprite->name = "Empty Sprite";
                                    maker2d.add_game_object(std::move(emptySprite));
                                    Logger::log("Added Empty Sprite. Add a PNG in Object Properties to display it.");
                                }
                            }
                        }
                        ImGui::TreePop();
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }

            if (ImGui::Button("+ Add Scene", ImVec2(-1, 0)))
            {
                scenes.add_scene();
                maker3d.set_scene(&scenes.current());
                maker2d.set_scene(&scenes.current());
            }
        }
        if (openRenameModal)
        {
            const char *modalTitle = renameTarget == RenameTarget::Scene
                                         ? "Rename Scene###RenameItemModal"
                                         : "Rename Object###RenameItemModal";
            ImGui::OpenPopup(modalTitle);
        }
        const char *modalTitle = renameTarget == RenameTarget::Scene
                                     ? "Rename Scene###RenameItemModal"
                                     : "Rename Object###RenameItemModal";
        if (renameTarget != RenameTarget::None &&
            ImGui::BeginPopupModal(modalTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted(renameTarget == RenameTarget::Scene ? "Enter a scene name:" : "Enter an object name:");
            ImGui::SetNextItemWidth(280.0f);
            if (focusRenameInput)
            {
                ImGui::SetKeyboardFocusHere();
                focusRenameInput = false;
            }
            ImGui::InputText("##RenameValue", &renameBuffer);

            const bool canSave = !renameBuffer.empty() && renameSceneIndex >= 0 &&
                                 renameSceneIndex < static_cast<int>(scenes.size());
            ImGui::BeginDisabled(!canSave);
            if (ImGui::Button("Save", ImVec2(100.0f, 0.0f)))
            {
                Scene &targetScene = scenes.at(static_cast<std::size_t>(renameSceneIndex));
                if (renameTarget == RenameTarget::Scene)
                {
                    targetScene.name = renameBuffer;
                }
                else if (renameObjectIndex >= 0 && renameObjectIndex < static_cast<int>(targetScene.objects.size()))
                {
                    targetScene.objects[renameObjectIndex]->name = renameBuffer;
                }
                targetScene.dirty = true;
                renameTarget = RenameTarget::None;
                renameSceneIndex = -1;
                renameObjectIndex = -1;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(100.0f, 0.0f)))
            {
                renameTarget = RenameTarget::None;
                renameSceneIndex = -1;
                renameObjectIndex = -1;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        ImGui::EndDisabled();
    }
    ImGui::End();

    if (ImGui::Begin("Content Browser"))
    {
        if (assets.empty())
            ImGui::TextDisabled("No assets in the catalog yet.");

        for (const AssetEntry &asset : assets)
        {
            ImGui::PushID(asset.id.c_str());
            ImGui::Selectable(asset.name.c_str(), false);

            if (asset.loaded && ImGui::BeginDragDropSource())
            {
                ImGui::SetDragDropPayload("OPUSC_ASSET", asset.id.c_str(), asset.id.size() + 1);
                ImGui::Text("%s (%s)", asset.name.c_str(), asset.type.c_str());
                ImGui::EndDragDropSource();
            }

            ImGui::SameLine();
            ImGui::TextDisabled("[%s]", asset.type.c_str());
            ImGui::TextDisabled("%s", asset.path.c_str());
            if (!asset.loaded)
                ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "%s", asset.error.c_str());
            ImGui::PopID();
        }
    }
    ImGui::End();

    if (ImGui::Begin("Viewport"))
    {
        ImGui::BeginDisabled(previewState != PreviewState::Editing);
        transform_tool_button("##MoveTool", "Move", MakerTransformTool::Translate, activeMaker->transformTool, 0);
        ImGui::SameLine(0.0f, 3.0f);
        transform_tool_button("##RotateTool", "Rotate", MakerTransformTool::Rotate, activeMaker->transformTool, 1);
        ImGui::SameLine(0.0f, 3.0f);
        transform_tool_button("##ScaleTool", "Scale", MakerTransformTool::Scale, activeMaker->transformTool, 2);
        ImGui::SameLine(0.0f, 3.0f);
        const bool hitboxToolSelected = activeMaker->transformTool == MakerTransformTool::Hitbox;
        if (hitboxToolSelected)
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button("Hitbox"))
            activeMaker->transformTool = MakerTransformTool::Hitbox;
        if (hitboxToolSelected)
            ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Move the hitbox or drag its center handle to resize it. Enable Show Hitbox on the selected object.");
        ImGui::SameLine(0.0f, 10.0f);
        ImGui::Checkbox("Snap", &activeMaker->snappingEnabled);
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::SetNextItemWidth(76.0f);
        ImGui::DragFloat("##SnapStep", &activeMaker->snapStep, 0.1f, 0.1f, 1000.0f, "%.1f");
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Translation snap step (rotation: 15 degrees, scale: 0.1)");
        ImGui::EndDisabled();

        ImGui::SameLine(0.0f, 12.0f);
        if (preview_button("##PlayPreview", "Play scene preview", previewState == PreviewState::Playing, 0))
        {
            if (previewState == PreviewState::Editing)
                runtime.start(scenes.current(), mode, project_root_dir() / "scripts", &attackLibrary);
            previewState = PreviewState::Playing;
        }
        ImGui::SameLine(0.0f, 3.0f);
        if (preview_button("##PausePreview", "Pause or resume scene preview", previewState == PreviewState::Paused, 1))
        {
            if (previewState == PreviewState::Playing)
                previewState = PreviewState::Paused;
            else if (previewState == PreviewState::Paused)
                previewState = PreviewState::Playing;
        }
        ImGui::SameLine(0.0f, 3.0f);
        if (preview_button("##ResetPreview", "Stop preview and return to editing", false, 2))
        {
            runtime.stop();
            maker2d.clear_transient_vfx();
            maker3d.clear_transient_vfx();
            previewState = PreviewState::Editing;
        }
        if (previewState != PreviewState::Editing)
        {
            ImGui::SameLine(0.0f, 8.0f);
            ImGui::TextDisabled("%s", previewState == PreviewState::Playing ? "Playing" : "Paused");
        }
        ImGui::Separator();

        ImVec2 avail = ImGui::GetContentRegionAvail();
        const ImVec2 imageMin = ImGui::GetCursorScreenPos();
        const ImVec2 mousePosition = ImGui::GetMousePos();
        const bool overViewport = mousePosition.x >= imageMin.x && mousePosition.x <= imageMin.x + avail.x &&
                                  mousePosition.y >= imageMin.y && mousePosition.y <= imageMin.y + avail.y;
        const bool uiClickConsumed = GameUI::process_input(
            scenes.current(), imageMin, avail, previewState == PreviewState::Playing);
        if (previewState == PreviewState::Playing)
        {
            const bool attackClicked = overViewport && !uiClickConsumed &&
                                       ImGui::IsMouseClicked(ImGuiMouseButton_Left);
            const bool leftHeld = ImGui::IsMouseDown(ImGuiMouseButton_Left);
            for (ECS::Entity entity : runtime.world().registry().view<ECS::SceneObjectLink,
                                                                        ECS::AnimationController>())
            {
                GameObject *object = runtime.world().registry().get<ECS::SceneObjectLink>(entity).object;
                if (object == nullptr)
                    continue;
                std::string objectName = object->name;
                std::transform(objectName.begin(), objectName.end(), objectName.begin(),
                               [](unsigned char character)
                               { return static_cast<char>(std::tolower(character)); });
                if (objectName != "player")
                    continue;

                ECS::AnimationController &animation =
                    runtime.world().registry().get<ECS::AnimationController>(entity);
                if (attackClicked)
                {
                    animation.attackHeld = true;
                    animation.play("attack");
                }
                else if (animation.attackHeld && !leftHeld)
                {
                    animation.attackHeld = false;
                }
            }
            runtime.update(deltaTime);
            ECS::Registry &registry = runtime.world().registry();
            for (ECS::Entity entity : registry.view<ECS::VFXEvent>())
            {
                const ECS::VFXEvent event = registry.get<ECS::VFXEvent>(entity);
                if (mode == Modes::Mode::Maker2D)
                    maker2d.queue_transient_vfx(event.preset, event.position, event.scale);
                else
                    maker3d.queue_transient_vfx(event.preset, event.position, event.scale);
                registry.destroy(entity);
            }
        }
        if (previewState != PreviewState::Editing)
        {
            std::vector<RuntimeProjectileVisual> visuals;
            const ECS::Registry &registry = runtime.world().registry();
            for (ECS::Entity entity : registry.view<ECS::Projectile, ECS::Transform>())
            {
                const ECS::Projectile &projectile = registry.get<ECS::Projectile>(entity);
                const ECS::Transform &transform = registry.get<ECS::Transform>(entity);
                visuals.push_back({transform.position, transform.scale, projectile.tint,
                                   projectile.spriteAssetId});
            }
            if (mode == Modes::Mode::Maker2D)
            {
                maker2d.set_runtime_projectiles(std::move(visuals));
                maker3d.clear_runtime_projectiles();
            }
            else
            {
                maker3d.set_runtime_projectiles(std::move(visuals));
                maker2d.clear_runtime_projectiles();
            }
        }
        else
        {
            maker2d.clear_runtime_projectiles();
            maker3d.clear_runtime_projectiles();
        }
        float scale = ImGui::GetIO().DisplayFramebufferScale.x; // Important for Mac Retina!
        int texW = (int)(avail.x * scale);
        int texH = (int)(avail.y * scale);

        if (started && texW > 0 && texH > 0)
        {
            update_game_fbo(texW, texH);

            glBindFramebuffer(GL_FRAMEBUFFER, gameFBO);
            glViewport(0, 0, texW, texH);
            clear();

            if (mode == Modes::Mode::Maker3D)
                maker3d.show(deltaTime, overViewport &&
                                            !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId),
                             previewState == PreviewState::Playing ? deltaTime : 0.0f,
                             previewState == PreviewState::Editing);
            else
                maker2d.show(previewState == PreviewState::Playing ? deltaTime : 0.0f);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            int fbW, fbH;
            glfwGetFramebufferSize(window, &fbW, &fbH);
            glViewport(0, 0, fbW, fbH);

            ImGui::Image((ImTextureID)(intptr_t)gameTexture, avail, ImVec2(0, 1), ImVec2(1, 0));
            if (previewState != PreviewState::Editing)
                GameUI::render_runtime(scenes.current(), imageMin, avail);

            if (previewState == PreviewState::Editing && ImGui::BeginDragDropTarget())
            {
                if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("OPUSC_ASSET"))
                {
                    const std::string assetId(static_cast<const char *>(payload->Data));
                    const auto asset = std::find_if(assets.begin(), assets.end(),
                                                    [&](const AssetEntry &item)
                                                    { return item.id == assetId; });
                    if (asset != assets.end() && asset->loaded)
                    {
                        const ImVec2 mouse = ImGui::GetMousePos();
                        const glm::vec2 normalizedPoint(
                            (mouse.x - imageMin.x) / avail.x,
                            (mouse.y - imageMin.y) / avail.y);
                        if (mode == Modes::Mode::Maker3D && asset->type == "model")
                        {
                            const glm::vec3 position = maker3d.world_position_from_viewport_point(
                                normalizedPoint, avail.x / avail.y);
                            maker3d.add_model_instance(assetId, position);
                            maker3d.objects().back()->name = asset->name;
                            Logger::log("Added model to 3D Maker: " + asset->name);
                        }
                        else if (mode == Modes::Mode::Maker2D && asset->type == "sprite")
                        {
                            const glm::vec2 position = maker2d.world_position_from_viewport_point(
                                normalizedPoint, avail.x / avail.y);
                            maker2d.add_sprite(assetId, position);
                            maker2d.objects().back()->name = asset->name;
                            Logger::log("Added sprite to 2D Maker: " + asset->name);
                        }
                        else
                        {
                            Logger::log("That asset type cannot be dropped into this Maker.");
                        }
                    }
                }
                ImGui::EndDragDropTarget();
            }

            if (previewState == PreviewState::Editing && mode == Modes::Mode::Maker3D)
            {
                maker3d.manipulate_selected_model(imageMin.x, imageMin.y, avail.x, avail.y);
            }
            else if (previewState == PreviewState::Editing)
            {
                maker2d.manipulate_selected_sprite(imageMin.x, imageMin.y, avail.x, avail.y);
            }
            if (mode == Modes::Mode::Maker3D)
                maker3d.draw_hitbox_overlays(imageMin.x, imageMin.y, avail.x, avail.y);
            else
                maker2d.draw_hitbox_overlays(imageMin.x, imageMin.y, avail.x, avail.y);

            const ImVec2 mouse = ImGui::GetMousePos();
            if (previewState == PreviewState::Editing && overViewport &&
                ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !uiClickConsumed && !ImGuizmo::IsOver())
            {
                const glm::vec2 normalizedPoint(
                    (mouse.x - imageMin.x) / avail.x,
                    (mouse.y - imageMin.y) / avail.y);
                if (mode == Modes::Mode::Maker3D)
                    maker3d.select_model_from_viewport_point(normalizedPoint, avail.x / avail.y);
                else
                    maker2d.select_sprite_from_viewport_point(normalizedPoint, avail.x / avail.y);
            }
        }
        else
        {
            ImGui::TextUnformatted("Select a mode from the Side Panel.");
        }
    }
    ImGui::End();

    spriteSheetEditor.draw(maker2d, assets, project_root_dir(), mode == Modes::Mode::Maker2D, deltaTime);
    vfxEditor.draw(vfxLibrary, maker2d, maker3d, mode == Modes::Mode::Maker2D,
                   previewState == PreviewState::Editing);
    attackEditor.draw(attackLibrary, assets, vfxLibrary);
    GameUI::draw_editor(scenes.current(), assets);

    if (ImGui::Begin("Logs"))
    {
        for (auto &log : Logger::Logs)
        {
            ImGui::Text("%s", log.c_str());
        }
    }
    ImGui::End();

    scenes.save_dirty();
}

void apply_gray_theme()
{
    ImGui::StyleColorsDark();
    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.ChildRounding = 4.0f;
    style.FrameRounding = 3.0f;
    style.PopupRounding = 4.0f;
    style.ScrollbarRounding = 7.0f;
    style.GrabRounding = 3.0f;
    style.TabRounding = 4.0f;

    ImVec4 *colors = style.Colors;
    const ImVec4 text(0.88f, 0.88f, 0.88f, 1.00f);
    const ImVec4 mutedText(0.56f, 0.56f, 0.56f, 1.00f);
    const ImVec4 background(0.105f, 0.105f, 0.105f, 1.00f);
    const ImVec4 panel(0.14f, 0.14f, 0.14f, 1.00f);
    const ImVec4 frame(0.20f, 0.20f, 0.20f, 1.00f);
    const ImVec4 hovered(0.29f, 0.29f, 0.29f, 1.00f);
    const ImVec4 active(0.36f, 0.36f, 0.36f, 1.00f);
    const ImVec4 border(0.31f, 0.31f, 0.31f, 1.00f);
    const ImVec4 highlight(0.72f, 0.72f, 0.72f, 1.00f);

    colors[ImGuiCol_Text] = text;
    colors[ImGuiCol_TextDisabled] = mutedText;
    colors[ImGuiCol_WindowBg] = background;
    colors[ImGuiCol_ChildBg] = background;
    colors[ImGuiCol_PopupBg] = panel;
    colors[ImGuiCol_Border] = border;
    colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.20f);
    colors[ImGuiCol_FrameBg] = frame;
    colors[ImGuiCol_FrameBgHovered] = hovered;
    colors[ImGuiCol_FrameBgActive] = active;
    colors[ImGuiCol_TitleBg] = panel;
    colors[ImGuiCol_TitleBgActive] = frame;
    colors[ImGuiCol_TitleBgCollapsed] = background;
    colors[ImGuiCol_MenuBarBg] = panel;
    colors[ImGuiCol_ScrollbarBg] = background;
    colors[ImGuiCol_ScrollbarGrab] = frame;
    colors[ImGuiCol_ScrollbarGrabHovered] = hovered;
    colors[ImGuiCol_ScrollbarGrabActive] = active;
    colors[ImGuiCol_CheckMark] = highlight;
    colors[ImGuiCol_CheckboxSelectedBg] = active;
    colors[ImGuiCol_SliderGrab] = ImVec4(0.58f, 0.58f, 0.58f, 1.0f);
    colors[ImGuiCol_SliderGrabActive] = highlight;
    colors[ImGuiCol_Button] = frame;
    colors[ImGuiCol_ButtonHovered] = hovered;
    colors[ImGuiCol_ButtonActive] = active;
    colors[ImGuiCol_Header] = frame;
    colors[ImGuiCol_HeaderHovered] = hovered;
    colors[ImGuiCol_HeaderActive] = active;
    colors[ImGuiCol_Separator] = border;
    colors[ImGuiCol_SeparatorHovered] = hovered;
    colors[ImGuiCol_SeparatorActive] = active;
    colors[ImGuiCol_ResizeGrip] = ImVec4(0.48f, 0.48f, 0.48f, 0.35f);
    colors[ImGuiCol_ResizeGripHovered] = hovered;
    colors[ImGuiCol_ResizeGripActive] = active;
    colors[ImGuiCol_InputTextCursor] = highlight;
    colors[ImGuiCol_TabHovered] = hovered;
    colors[ImGuiCol_Tab] = frame;
    colors[ImGuiCol_TabSelected] = active;
    colors[ImGuiCol_TabSelectedOverline] = highlight;
    colors[ImGuiCol_TabDimmed] = panel;
    colors[ImGuiCol_TabDimmedSelected] = frame;
    colors[ImGuiCol_TabDimmedSelectedOverline] = border;
    colors[ImGuiCol_DockingPreview] = ImVec4(0.72f, 0.72f, 0.72f, 0.35f);
    colors[ImGuiCol_DockingEmptyBg] = background;
    colors[ImGuiCol_PlotLines] = mutedText;
    colors[ImGuiCol_PlotLinesHovered] = highlight;
    colors[ImGuiCol_PlotHistogram] = ImVec4(0.62f, 0.62f, 0.62f, 1.0f);
    colors[ImGuiCol_PlotHistogramHovered] = highlight;
    colors[ImGuiCol_TableHeaderBg] = frame;
    colors[ImGuiCol_TableBorderStrong] = border;
    colors[ImGuiCol_TableBorderLight] = ImVec4(0.24f, 0.24f, 0.24f, 1.00f);
    colors[ImGuiCol_TableRowBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_TableRowBgAlt] = ImVec4(1.0f, 1.0f, 1.0f, 0.035f);
    colors[ImGuiCol_TextLink] = highlight;
    colors[ImGuiCol_TextSelectedBg] = ImVec4(0.62f, 0.62f, 0.62f, 0.30f);
    colors[ImGuiCol_TreeLines] = border;
    colors[ImGuiCol_DragDropTarget] = highlight;
    colors[ImGuiCol_DragDropTargetBg] = ImVec4(0.72f, 0.72f, 0.72f, 0.12f);
    colors[ImGuiCol_UnsavedMarker] = highlight;
    colors[ImGuiCol_NavCursor] = highlight;
    colors[ImGuiCol_NavWindowingHighlight] = highlight;
    colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.20f);
    colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.45f);
}


void initialize(GLFWwindow *appWindow)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    apply_gray_theme();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui_ImplGlfw_InitForOpenGL(appWindow, true);
    ImGui_ImplOpenGL3_Init("#version 330");
}

void shutdown()
{
    vfxEditor.shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void begin_frame()
{
    draw_imgui();
}

void draw_fps()
{
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 12.0f,
                                   viewport->WorkPos.y + 12.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.4f);
    ImGui::Begin("FPS", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                 ImGuiWindowFlags_NoDocking);
    ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
    ImGui::End();
}

void end_frame()
{
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);
}
}
