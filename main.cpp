#include <iostream>
#include <optional>
#include <vector>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <glm/glm.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <meshes.h>
#include <shader.h>

#include <imgui.h>
#include <imgui_internal.h>
#include <ImGuizmo.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include "misc/cpp/imgui_stdlib.h"

#include "object.h"
#include "shader.h"
#include "resource_manager.h"
#include "input_handler.h"
#include "maker3d.h"
#include "maker2d.h"
#include "mode.h"
#include "scenes.h"
#include "logger.h"
#include "json.h"
#include "physics.h"
#include "script_runtime.h"

double timeElapsed = glfwGetTime();
float deltaTime = 0;

Modes::Mode mode = Modes::Mode::Maker3D;

enum class PreviewState
{
    Editing,
    Playing,
    Paused
};

PreviewState previewState = PreviewState::Editing;

struct SceneObjectDragPayload
{
    int sceneIndex;
    int objectIndex;
};

Physics::SceneSnapshot previewSnapshot;

GLFWwindow *window;

std::vector<AssetEntry> assets;
std::vector<std::filesystem::path> pendingAssetDrops;

std::filesystem::path project_root_dir()
{
    const std::filesystem::path current = std::filesystem::current_path();
    if (std::filesystem::exists(current / "CMakeLists.txt"))
        return current;
    if (std::filesystem::exists(current.parent_path() / "CMakeLists.txt"))
        return current.parent_path();
    return current;
}

std::filesystem::path asset_catalog_file()
{
    return project_root_dir() / "assets.json";
}

std::string canonical_asset_path(const std::filesystem::path &path)
{
    std::error_code error;
    const std::filesystem::path resolvedPath = path.is_absolute() ? path : project_root_dir() / path;
    std::filesystem::path absolutePath = std::filesystem::absolute(resolvedPath, error);
    if (error)
        absolutePath = path;
    return absolutePath.lexically_normal().generic_string();
}

std::string stored_asset_path(const std::filesystem::path &path)
{
    const std::string canonicalPath = canonical_asset_path(path);
    std::error_code error;
    std::filesystem::path relativePath = std::filesystem::relative(
        canonicalPath, project_root_dir(), error);
    if (!error && !relativePath.empty() && *relativePath.begin() != "..")
        return relativePath.generic_string();
    return canonicalPath;
}

std::string asset_type_for_path(const std::filesystem::path &path)
{
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c)
                   { return static_cast<char>(std::tolower(c)); });
    if (extension == ".obj")
        return "model";
    if (extension == ".png" || extension == ".jpg" || extension == ".jpeg" ||
        extension == ".bmp" || extension == ".tga" || extension == ".gif")
        return "sprite";
    return {};
}

bool load_asset(AssetEntry &asset)
{
    asset.loaded = false;
    asset.error.clear();

    std::filesystem::path path(asset.path);
    if (path.is_relative())
        path = project_root_dir() / path;
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
    {
        asset.error = "File not found";
        Logger::log("Asset file not found: " + asset.path);
        return false;
    }

    if (asset.type == "sprite")
    {
        try
        {
            if (asset.id.empty())
                asset.id = canonical_asset_path(path);
            if (asset.name.empty())
                asset.name = path.stem().string();
            Texture2D &texture = ResourceManager::loadTexture(path.string().c_str(), true, asset.id.c_str());
            asset.loaded = texture.Width > 0 && texture.Height > 0;
            if (!asset.loaded)
                asset.error = "Could not load image";
            return asset.loaded;
        }
        catch (const std::exception &exception)
        {
            asset.error = exception.what();
            Logger::log("Could not load sprite: " + asset.path + " (" + asset.error + ")");
            return false;
        }
    }

    if (asset.type != "model" || asset_type_for_path(path) != "model")
    {
        asset.error = "Unsupported asset type";
        Logger::log("Unsupported asset type: " + asset.path);
        return false;
    }

    const std::string fullPath = path.string();
    Mesh mesh = get_obj_mesh(fullPath.c_str());
    if (mesh.vertexCount == 0)
    {
        asset.error = "Could not parse OBJ";
        Logger::log("Could not parse OBJ model: " + asset.path);
        return false;
    }

    if (asset.id.empty())
        asset.id = canonical_asset_path(path);
    if (asset.name.empty())
        asset.name = path.stem().string();

    ResourceManager::loadMesh(std::move(mesh), asset.id.c_str());
    asset.loaded = true;
    return true;
}

bool add_asset(const std::filesystem::path &path)
{
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c)
                   { return static_cast<char>(std::tolower(c)); });
    const std::string type = asset_type_for_path(path);
    if (type.empty())
    {
        Logger::log("Skipped unsupported asset file: " + path.string());
        return false;
    }

    const std::string key = canonical_asset_path(path);
    for (const AssetEntry &asset : assets)
    {
        if (canonical_asset_path(asset.path) == key)
        {
            Logger::log("Asset already in Content Browser: " + asset.name);
            return false;
        }
    }

    AssetEntry asset;
    asset.id = key;
    asset.name = path.stem().string();
    asset.path = stored_asset_path(path);
    asset.type = type;
    load_asset(asset);
    assets.push_back(std::move(asset));

    try
    {
        Json::save_assets(assets, asset_catalog_file().string());
    }
    catch (const std::exception &exception)
    {
        Logger::log(std::string("Could not save assets.json: ") + exception.what());
    }
    return true;
}

void asset_drop_callback(GLFWwindow *, int pathCount, const char **paths)
{
    for (int i = 0; i < pathCount; ++i)
        pendingAssetDrops.emplace_back(paths[i]);
}

void process_model_drops()
{
    for (const auto &path : pendingAssetDrops)
        add_asset(path);
    pendingAssetDrops.clear();
}

std::string asset_name_for_id(const std::string &id)
{
    for (const AssetEntry &asset : assets)
        if (asset.id == id)
            return asset.name;
    return id;
}

void load_asset_catalog()
{
    const std::filesystem::path catalogFile = asset_catalog_file();
    const bool catalogExists = std::filesystem::exists(catalogFile);
    try
    {
        assets = Json::load_assets(catalogFile.string());
    }
    catch (const std::exception &exception)
    {
        Logger::log(std::string("Could not read assets.json: ") + exception.what());
        assets.clear();
    }

    for (AssetEntry &asset : assets)
        load_asset(asset);

    if (!catalogExists)
    {
        try
        {
            Json::save_assets(assets, catalogFile.string());
        }
        catch (const std::exception &exception)
        {
            Logger::log(std::string("Could not save assets.json: ") + exception.what());
        }
    }
}

void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    glViewport(0, 0, width, height);
}

void clear()
{
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

bool started = false;
void start()
{
    started = true;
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
    const ImU32 background = ImGui::GetColorU32(selected ? ImGuiCol_ButtonActive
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

bool draw_object_properties(GameObject &object, Modes::Mode currentMode)
{
    bool changed = false;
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

        changed |= ImGui::InputFloat4("Hitbox", &object.hitbox.x);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Local XYZ offset and size multiplier; 0.5 matches the object's scale.");
        changed |= ImGui::Checkbox("Show Hitbox", &object.showhitbox);
        changed |= ImGui::Checkbox("Rigid Body", &object.rigidBody);
        changed |= ImGui::Checkbox("Gravity", &object.gravity);
        changed |= ImGui::InputFloat2("Scale", &object._scale.x);
        changed |= ImGui::InputFloat2("Position", &object._position.x);
        changed |= ImGui::InputFloat("Rotation", &object.rotate);
    }
    else
    {
        changed |= ImGui::InputFloat4("Hitbox", &object.hitbox.x);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Local XYZ offset and size multiplier; 0.5 matches the object's scale.");
        changed |= ImGui::Checkbox("Show Hitbox", &object.showhitbox);
        changed |= ImGui::Checkbox("Rigid Body", &object.rigidBody);
        changed |= ImGui::Checkbox("Gravity", &object.gravity);
        changed |= ImGui::InputFloat3("Scale", &object._scale.x);
        changed |= ImGui::InputFloat3("Position", &object._position.x);
        if (currentMode == Modes::Mode::Maker3D)
            changed |= ImGui::InputFloat3("Rotation", &object.rotation3D.x);
    }

    const auto texture = ResourceManager::Textures.find(object.texture);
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

GLuint gameFBO = 0, gameTexture = 0, gameDepthBuffer = 0;
int fboWidth = 0, fboHeight = 0;

void update_game_fbo(int width, int height)
{
    if (width <= 0 || height <= 0)
        return;
    if (width == fboWidth && height == fboHeight && gameFBO != 0)
        return;

    fboWidth = width;
    fboHeight = height;

    if (gameFBO == 0)
        glGenFramebuffers(1, &gameFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, gameFBO);

    if (gameTexture == 0)
        glGenTextures(1, &gameTexture);
    glBindTexture(GL_TEXTURE_2D, gameTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gameTexture, 0);

    if (gameDepthBuffer == 0)
        glGenRenderbuffers(1, &gameDepthBuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, gameDepthBuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, gameDepthBuffer);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cerr << "Game framebuffer is incomplete" << std::endl;

    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void editor_ui(Maker3D &maker3d, Maker2D &maker2d, Scenes &scenes)
{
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
        ImGui::DockBuilderDockWindow("Content Browser", browserId);
        ImGui::DockBuilderDockWindow("Logs", logsId);
        ImGui::DockBuilderFinish(dockspaceId);
    }

    if (ImGui::Begin("Side Panel"))
    {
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
                                    if (draw_object_properties(object, mode))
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
                Physics::capture_scene(scenes.current(), previewSnapshot);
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
            Physics::restore_scene(scenes.current(), previewSnapshot);
            previewState = PreviewState::Editing;
        }
        if (previewState != PreviewState::Editing)
        {
            ImGui::SameLine(0.0f, 8.0f);
            ImGui::TextDisabled("%s", previewState == PreviewState::Playing ? "Playing" : "Paused");
        }
        ImGui::Separator();

        if (previewState == PreviewState::Playing)
        {
            Scripts::update_scene(scenes.current(), deltaTime, project_root_dir() / "scripts");
            Physics::step_scene(scenes.current(), mode, deltaTime);
        }

        ImVec2 avail = ImGui::GetContentRegionAvail();
        const ImVec2 imageMin = ImGui::GetCursorScreenPos();
        const ImVec2 mousePosition = ImGui::GetMousePos();
        const bool overViewport = mousePosition.x >= imageMin.x && mousePosition.x <= imageMin.x + avail.x &&
                                  mousePosition.y >= imageMin.y && mousePosition.y <= imageMin.y + avail.y;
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
                                           !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId));
            else
                maker2d.show(deltaTime);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            int fbW, fbH;
            glfwGetFramebufferSize(window, &fbW, &fbH);
            glViewport(0, 0, fbW, fbH);

            ImGui::Image((ImTextureID)(intptr_t)gameTexture, avail, ImVec2(0, 1), ImVec2(1, 0));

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
                ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGuizmo::IsOver())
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

void tick(Maker3D &maker3d, Maker2D &maker2d, Scenes &scenes)
{
    double currentTime = glfwGetTime();
    deltaTime = currentTime - timeElapsed;
    timeElapsed = currentTime;

    if (deltaTime > 0.1)
        deltaTime = 0.1;

    clear();
    draw_imgui();
    editor_ui(maker3d, maker2d, scenes);

    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 12.0f,
               viewport->WorkPos.y + 12.0f),
        ImGuiCond_Always,
        ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.4f);
    ImGui::Begin("FPS", nullptr,
                 ImGuiWindowFlags_NoDecoration |
                     ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoDocking);
    ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(window);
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

void ui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    apply_gray_theme();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");
}

void init_program()
{
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    window = glfwCreateWindow(2560, 1600, "OpusC", NULL, NULL);
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return;
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetDropCallback(window, asset_drop_callback);

    ui();
}

void create_graphics_pipeline()
{
    ResourceManager::loadShader("../shaders/vert.glsl", "../shaders/frag.glsl", "base");
    ResourceManager::loadShader("../shaders/cube.vert.glsl", "../shaders/cube.frag.glsl", "cube");
    ResourceManager::loadShader("../shaders/grid.vert.glsl", "../shaders/grid.frag.glsl", "grid");
    ResourceManager::loadShader("../shaders/grid2d.vert.glsl", "../shaders/grid2d.frag.glsl", "grid2d");
    ResourceManager::loadShader("../shaders/sprite.vs", "../shaders/sprite.frag", "maker2d_sprite");
}

void main_loop()
{
    Maker3D maker3d = Maker3D();
    Maker2D maker2d = Maker2D();
    Scenes scenes;
    scenes.load_from_directory(project_root_dir() / "scenes");
    maker3d.set_scene(&scenes.current());
    maker2d.set_scene(&scenes.current());
    start();

    while (!glfwWindowShouldClose(window))
    {
        InputHandler::processInput(window);
        glfwPollEvents();
        process_model_drops();
        tick(maker3d, maker2d, scenes);
    }
    Scripts::unload_all();
}

void clean_up()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwTerminate();
    ResourceManager::clear();
}

void vertex_specifications()
{
    Mesh cube = get_cube();
    Mesh square = get_square();
    ResourceManager::loadMesh(cube, "cube");
    ResourceManager::loadMesh(square, "square");

    load_asset_catalog();
}

int main()
{
    init_program();
    vertex_specifications();
    create_graphics_pipeline();
    main_loop();
    clean_up();

    return 0;
}
