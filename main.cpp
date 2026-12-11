#include <iostream>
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


#include "object.h"
#include "shader.h"
#include "resource_manager.h"
#include "input_handler.h"
#include "maker3d.h"
#include "maker2d.h"
#include "scenes.h"
#include "logger.h"
#include "json.h"
#include "script_runtime.h"
#include "audio.h"
#include "vfx_library.h"
#include "attack_library.h"
#include "editor_ui.h"
#include "ecs/preview_runtime.h"
#include "ecs/input_system.h"

double timeElapsed = glfwGetTime();
float deltaTime = 0;


struct SceneObjectDragPayload
{
    int sceneIndex;
    int objectIndex;
};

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

void tick(Maker3D &maker3d, Maker2D &maker2d, Scenes &scenes,
          ECS::PreviewRuntime &previewRuntime, VFX::Library &vfxLibrary,
          Attacks::Library &attackLibrary)
{
    double currentTime = glfwGetTime();
    deltaTime = currentTime - timeElapsed;
    timeElapsed = currentTime;

    if (deltaTime > 0.1)
        deltaTime = 0.1;

    clear();
    EditorUI::begin_frame();
    EditorUI::draw(maker3d, maker2d, scenes, previewRuntime, vfxLibrary, attackLibrary);
    EditorUI::draw_fps();
    EditorUI::end_frame();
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

    EditorUI::initialize(window);
}

void create_graphics_pipeline()
{
    ResourceManager::loadShader("../shaders/vert.glsl", "../shaders/frag.glsl", "base");
    ResourceManager::loadShader("../shaders/cube.vert.glsl", "../shaders/cube.frag.glsl", "cube");
    ResourceManager::loadShader("../shaders/grid.vert.glsl", "../shaders/grid.frag.glsl", "grid");
    ResourceManager::loadShader("../shaders/grid2d.vert.glsl", "../shaders/grid2d.frag.glsl", "grid2d");
    ResourceManager::loadShader("../shaders/sprite.vs", "../shaders/sprite.frag", "maker2d_sprite");
    ResourceManager::loadShader("../shaders/vfx.vert", "../shaders/vfx.frag", "vfx");
    ResourceManager::loadShader("../shaders/projectile.vert", "../shaders/projectile.frag", "projectile");
}

void main_loop()
{
    Maker3D maker3d = Maker3D();
    Maker2D maker2d = Maker2D();
    Scenes scenes;
    ECS::PreviewRuntime previewRuntime;
    VFX::Library vfxLibrary;
    Attacks::Library attackLibrary;
    attackLibrary.load(project_root_dir() / "attacks");
    vfxLibrary.load(project_root_dir() / "vfx", project_root_dir() / "shaders/vfx.frag");
    maker2d.vfxLibrary = &vfxLibrary;
    maker3d.vfxLibrary = &vfxLibrary;
    previewRuntime.add_system(ECS::make_keyboard_input_system(window));
    scenes.load_from_directory(project_root_dir() / "scenes");
    maker3d.set_scene(&scenes.current());
    maker2d.set_scene(&scenes.current());
    start();

    while (!glfwWindowShouldClose(window))
    {
        InputHandler::processInput(window);
        glfwPollEvents();
        process_model_drops();
        tick(maker3d, maker2d, scenes, previewRuntime, vfxLibrary, attackLibrary);
    }
    Scripts::unload_all();
}

void clean_up()
{
    Audio::shutdown();
    EditorUI::shutdown();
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
    Audio::initialize(project_root_dir());
    vertex_specifications();
    create_graphics_pipeline();
    main_loop();
    clean_up();

    return 0;
}
