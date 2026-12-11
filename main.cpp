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

#include "miniaudio.h"
#include "object.h"
#include "shader.h"
#include "pong.h"
#include "breakout.h"
#include "resource_manager.h"
#include "flappy.h"
#include "enums.h"
#include "input_handler.h"
#include "platform.h"
#include "sandbox.h"
#include "resource_manager.h"
#include "logger.h"
#include "json.h"

double timeElapsed = glfwGetTime();
float deltaTime = 0;

ma_engine engine;
PlayerController controller;

SpriteRenderer *renderer = nullptr;

Enums::Game game = Enums::Game::Sandbox;
std::vector<std::unique_ptr<GameObject>> *curr_objects = nullptr;

GLFWwindow *window;

std::vector<ModelAssetEntry> modelAssets;
std::vector<std::filesystem::path> pendingModelDrops;

std::filesystem::path project_root_dir()
{
    const std::filesystem::path current = std::filesystem::current_path();
    if (std::filesystem::exists(current / "CMakeLists.txt"))
        return current;
    if (std::filesystem::exists(current.parent_path() / "CMakeLists.txt"))
        return current.parent_path();
    return current;
}

std::filesystem::path model_catalog_file()
{
    return project_root_dir() / "assets.json";
}

std::string canonical_model_path(const std::filesystem::path &path)
{
    std::error_code error;
    const std::filesystem::path resolvedPath = path.is_absolute() ? path : project_root_dir() / path;
    std::filesystem::path absolutePath = std::filesystem::absolute(resolvedPath, error);
    if (error)
        absolutePath = path;
    return absolutePath.lexically_normal().generic_string();
}

std::string stored_model_path(const std::filesystem::path &path)
{
    const std::string canonicalPath = canonical_model_path(path);
    std::error_code error;
    std::filesystem::path relativePath = std::filesystem::relative(
        canonicalPath, project_root_dir(), error);
    if (!error && !relativePath.empty() && *relativePath.begin() != "..")
        return relativePath.generic_string();
    return canonicalPath;
}

bool load_model_asset(ModelAssetEntry &asset)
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
        Logger::log("Model file not found: " + asset.path);
        return false;
    }

    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c)
                   { return static_cast<char>(std::tolower(c)); });
    if (extension != ".obj")
    {
        asset.error = "Only OBJ models are supported";
        Logger::log("Unsupported model type: " + asset.path);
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
        asset.id = canonical_model_path(path);
    if (asset.name.empty())
        asset.name = path.stem().string();

    ResourceManager::loadMesh(std::move(mesh), asset.id.c_str());
    asset.loaded = true;
    return true;
}

bool add_model_asset(const std::filesystem::path &path)
{
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c)
                   { return static_cast<char>(std::tolower(c)); });
    if (extension != ".obj")
    {
        Logger::log("Skipped non-OBJ file: " + path.string());
        return false;
    }

    const std::string key = canonical_model_path(path);
    for (const ModelAssetEntry &asset : modelAssets)
    {
        if (canonical_model_path(asset.path) == key)
        {
            Logger::log("Model already in Content Browser: " + asset.name);
            return false;
        }
    }

    ModelAssetEntry asset;
    asset.id = key;
    asset.name = path.stem().string();
    asset.path = stored_model_path(path);
    load_model_asset(asset);
    modelAssets.push_back(std::move(asset));

    try
    {
        Json::save_model_assets(modelAssets, model_catalog_file().string());
    }
    catch (const std::exception &exception)
    {
        Logger::log(std::string("Could not save assets.json: ") + exception.what());
    }
    return true;
}

void model_drop_callback(GLFWwindow *, int pathCount, const char **paths)
{
    for (int i = 0; i < pathCount; ++i)
        pendingModelDrops.emplace_back(paths[i]);
}

void process_model_drops()
{
    for (const auto &path : pendingModelDrops)
        add_model_asset(path);
    pendingModelDrops.clear();
}

std::string model_name_for_id(const std::string &id)
{
    for (const ModelAssetEntry &asset : modelAssets)
        if (asset.id == id)
            return asset.name;
    return id;
}

void load_model_catalog()
{
    const std::filesystem::path catalogFile = model_catalog_file();
    const bool catalogExists = std::filesystem::exists(catalogFile);
    try
    {
        modelAssets = Json::load_model_assets(catalogFile.string());
    }
    catch (const std::exception &exception)
    {
        Logger::log(std::string("Could not read assets.json: ") + exception.what());
        modelAssets.clear();
    }

    for (ModelAssetEntry &asset : modelAssets)
        load_model_asset(asset);

    if (!catalogExists)
    {
        try
        {
            Json::save_model_assets(modelAssets, catalogFile.string());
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

void transform_tool_button(const char *id, const char *tooltip, SandboxTransformTool tool,
                           SandboxTransformTool &activeTool, int icon)
{
    const bool selected = activeTool == tool;
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(30.0f, 26.0f));
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImU32 background = ImGui::GetColorU32(selected ? ImGuiCol_ButtonActive :
                                                  ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered : ImGuiCol_Button);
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

void editor_ui(Pong &pong, Breakout &breakout, FlappyBird &flappy_bird, Platformer &platform, Sandbox &sandbox)
{
    if (game == Enums::Game::Sandbox)
    {
        curr_objects = &sandbox.gameObjects;
    }
    else
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        sandbox.mouseInitialized = false;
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
        if (ImGui::CollapsingHeader("Games"))
        {
            if (ImGui::Button("Pong", ImVec2(-1, 0)))
            {
                game = Enums::Game::Pong;
                curr_objects = &pong.objects;
                start();
            }
            if (ImGui::Button("Breakout", ImVec2(-1, 0)))
            {
                game = Enums::Game::Breakout;
                curr_objects = &breakout.objects;
                start();
            }
            if (ImGui::Button("Flappy Bird", ImVec2(-1, 0)))
            {
                game = Enums::Game::Flappy;
                curr_objects = &flappy_bird.objects;
                start();
            }
            if (ImGui::Button("Platformer", ImVec2(-1, 0)))
            {
                game = Enums::Game::Platform;
                curr_objects = &platform.objects;
                start();
            }
            if (ImGui::Button("3D Sandbox", ImVec2(-1, 0)))
            {
                game = Enums::Game::Sandbox;
                curr_objects = &sandbox.gameObjects;
                sandbox.mouseInitialized = false;
                start();
            }
        }

        if (ImGui::CollapsingHeader("Object Properties"))
        {
            if (curr_objects != nullptr)
            {
                for (int i = 0; i < curr_objects->size(); i++)
                {
                    auto &object = (*curr_objects)[i];
                    ImGui::PushID(i);

                    std::string name = object->name.empty()
                                           ? "Object " + std::to_string(i)
                                           : object->name;

                    if (ImGui::TreeNode("##Object", "%s", name.c_str()))
                    {
                        ImGui::InputText("Name", &object->name);

                        ImGui::InputFloat3("Scale", &object->_scale.x);
                        ImGui::InputFloat3("Position", &object->_position.x);
                        ImGui::InputFloat3("Velocity", &object->_velocity.x);
                        if (game == Enums::Game::Sandbox)
                            ImGui::InputFloat3("Rotation", &object->rotation3D.x);

                        const auto texture = ResourceManager::Textures.find(object->texture);
                        if (texture != ResourceManager::Textures.end())
                            ImGui::Image((ImTextureID)(intptr_t)texture->second.ID, ImVec2(128, 128));
                        ImGui::TreePop();
                    }

                    ImGui::PopID();
                }
            }

            if (curr_objects != nullptr)
            {
                if (ImGui::Button("+", ImVec2(-1, 0)))
                {
                    GameObject new_object = GameObject(
                        glm::vec3(0.0f),
                        glm::vec3(0.0f),
                        glm::vec3(0.0f));
                    new_object.texture = "player";

                    curr_objects->push_back(std::make_unique<GameObject>(new_object));
                }
            }
        }

        if (ImGui::CollapsingHeader("Scene Hierarchy"))
        {
            if (sandbox.gameObjects.empty())
            {
            }
            else if (ImGui::BeginTable("SandboxHierarchy", 2,
                                       ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings))
            {
                ImGui::TableSetupColumn("Object", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("##Delete", ImGuiTableColumnFlags_WidthFixed, 28.0f);
                for (int i = 0; i < static_cast<int>(sandbox.gameObjects.size()); ++i)
                {
                    ImGui::TableNextRow();
                    ImGui::PushID(i);
                    const GameObject &object = *sandbox.gameObjects[i];
                    const std::string label = (object.name.empty() ? model_name_for_id(object.assetId) : object.name) +
                                              " " + std::to_string(i + 1);
                    ImGui::TableSetColumnIndex(0);
                    if (ImGui::Selectable(label.c_str(), sandbox.selectedInstance == i,
                                          ImGuiSelectableFlags_SpanAvailWidth))
                        sandbox.selectedInstance = i;

                    ImGui::TableSetColumnIndex(1);
                    if (ImGui::SmallButton("X"))
                    {
                        sandbox.gameObjects.erase(sandbox.gameObjects.begin() + i);
                        if (sandbox.gameObjects.empty())
                            sandbox.selectedInstance = -1;
                        else if (sandbox.selectedInstance == i)
                            sandbox.selectedInstance = std::min(i, static_cast<int>(sandbox.gameObjects.size()) - 1);
                        else if (sandbox.selectedInstance > i)
                            --sandbox.selectedInstance;
                        ImGui::PopID();
                        break;
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
        }

    }
    ImGui::End();

    if (ImGui::Begin("Content Browser"))
    {
        ImGui::TextWrapped("Drag OBJ files from your file browser into the app to add them.");
        ImGui::TextDisabled("Hold right mouse in the Sandbox to look around.");
        ImGui::Separator();

        if (modelAssets.empty())
            ImGui::TextDisabled("No models in the catalog yet.");

        for (const ModelAssetEntry &asset : modelAssets)
        {
            ImGui::PushID(asset.id.c_str());
            ImGui::Selectable(asset.name.c_str(), false);

            if (asset.loaded && ImGui::BeginDragDropSource())
            {
                ImGui::SetDragDropPayload("OPUSC_MODEL_ASSET", asset.id.c_str(), asset.id.size() + 1);
                ImGui::Text("%s", asset.name.c_str());
                ImGui::EndDragDropSource();
            }

            ImGui::TextDisabled("%s", asset.path.c_str());
            if (!asset.loaded)
                ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "%s", asset.error.c_str());
            ImGui::PopID();
        }
    }
    ImGui::End();

    if (ImGui::Begin("Viewport"))
    {
        if (game == Enums::Game::Sandbox)
        {
            transform_tool_button("##MoveTool", "Move", SandboxTransformTool::Translate, sandbox.transformTool, 0);
            ImGui::SameLine(0.0f, 3.0f);
            transform_tool_button("##RotateTool", "Rotate", SandboxTransformTool::Rotate, sandbox.transformTool, 1);
            ImGui::SameLine(0.0f, 3.0f);
            transform_tool_button("##ScaleTool", "Scale", SandboxTransformTool::Scale, sandbox.transformTool, 2);
            ImGui::SameLine(0.0f, 10.0f);
            ImGui::Checkbox("Snap", &sandbox.snappingEnabled);
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::SetNextItemWidth(76.0f);
            ImGui::DragFloat("##SnapStep", &sandbox.translationSnap, 0.1f, 0.1f, 10.0f, "%.1f");
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Translation snap step (rotation: 15 degrees, scale: 0.1)");
            ImGui::Separator();
        }

        ImVec2 avail = ImGui::GetContentRegionAvail();
        float scale = ImGui::GetIO().DisplayFramebufferScale.x; // Important for Mac Retina!
        int texW = (int)(avail.x * scale);
        int texH = (int)(avail.y * scale);

        if (started && texW > 0 && texH > 0)
        {
            update_game_fbo(texW, texH);

            glBindFramebuffer(GL_FRAMEBUFFER, gameFBO);
            glViewport(0, 0, texW, texH);
            clear();

            if (game == Enums::Game::Pong)
                pong.play(deltaTime, controller);
            else if (game == Enums::Game::Breakout)
                breakout.play(deltaTime, controller);
            else if (game == Enums::Game::Flappy)
                flappy_bird.play(deltaTime, controller);
            else if (game == Enums::Game::Platform)
                platform.play(deltaTime, controller);
            else if (game == Enums::Game::Sandbox)
                sandbox.show(deltaTime);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            int fbW, fbH;
            glfwGetFramebufferSize(window, &fbW, &fbH);
            glViewport(0, 0, fbW, fbH);

            const ImVec2 imageMin = ImGui::GetCursorScreenPos();
            ImGui::Image((ImTextureID)(intptr_t)gameTexture, avail, ImVec2(0, 1), ImVec2(1, 0));

            if (game == Enums::Game::Sandbox)
            {
                if (ImGui::BeginDragDropTarget())
                {
                    if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("OPUSC_MODEL_ASSET"))
                    {
                        const std::string assetId(static_cast<const char *>(payload->Data));
                        const ImVec2 mouse = ImGui::GetMousePos();
                        const glm::vec2 normalizedPoint(
                            (mouse.x - imageMin.x) / avail.x,
                            (mouse.y - imageMin.y) / avail.y);
                        const glm::vec3 position = sandbox.world_position_from_viewport_point(
                            normalizedPoint, avail.x / avail.y);
                        sandbox.add_model_instance(assetId, position);
                        Logger::log("Added model to Sandbox: " + model_name_for_id(assetId));
                    }
                    ImGui::EndDragDropTarget();
                }

                sandbox.manipulate_selected_model(imageMin.x, imageMin.y, avail.x, avail.y);

                const ImVec2 mouse = ImGui::GetMousePos();
                const bool overViewport = mouse.x >= imageMin.x && mouse.x <= imageMin.x + avail.x &&
                                          mouse.y >= imageMin.y && mouse.y <= imageMin.y + avail.y;
                if (overViewport && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGuizmo::IsOver())
                {
                    const glm::vec2 normalizedPoint(
                        (mouse.x - imageMin.x) / avail.x,
                        (mouse.y - imageMin.y) / avail.y);
                    sandbox.select_model_from_viewport_point(normalizedPoint, avail.x / avail.y);
                }
            }
        }
        else
        {
            ImGui::TextUnformatted("Select a game from the Side Panel.");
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
}

void tick(Pong &pong, Breakout &breakout, FlappyBird &flappy_bird, Platformer &platform, Sandbox &sandbox)
{
    double currentTime = glfwGetTime();
    deltaTime = currentTime - timeElapsed;
    timeElapsed = currentTime;

    if (deltaTime > 0.1)
        deltaTime = 0.1;

    clear();
    draw_imgui();
    editor_ui(pong, breakout, flappy_bird, platform, sandbox);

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

void ui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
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
    glfwSetDropCallback(window, model_drop_callback);

    ui();
    ma_engine_init(NULL, &engine);
}

void create_graphics_pipeline()
{
    ResourceManager::loadShader("../shaders/vert.glsl", "../shaders/frag.glsl", "base");
    ResourceManager::loadShader("../shaders/cube.vert.glsl", "../shaders/cube.frag.glsl", "cube");
    ResourceManager::loadShader("../shaders/grid.vert.glsl", "../shaders/grid.frag.glsl", "grid");
}

void main_loop()
{
    Pong pong = Pong();
    Breakout breakout = Breakout();
    FlappyBird flappy = FlappyBird();
    Platformer platformer = Platformer();
    Sandbox sandbox = Sandbox();
    curr_objects = &sandbox.gameObjects;
    start();
    controller = PlayerController();

    while (!glfwWindowShouldClose(window))
    {
        InputHandler::processInput(window, game, &controller);
        glfwPollEvents();
        process_model_drops();
        tick(pong, breakout, flappy, platformer, sandbox);
    }
}

void clean_up()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwTerminate();
    ma_engine_uninit(&engine);
    ResourceManager::clear();
}

void vertex_specifications()
{
    Mesh cube = get_cube();
    Mesh square = get_square();
    ResourceManager::loadMesh(cube, "cube");
    ResourceManager::loadMesh(square, "square");

    load_model_catalog();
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
