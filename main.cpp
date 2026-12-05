#include <iostream>
#include <optional>
#include <vector>
#include <fstream>
#include <glm/glm.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <meshes.h>
#include <shader.h>

#include <imgui.h>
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

double timeElapsed = glfwGetTime();
float deltaTime = 0;

ma_engine engine;
PlayerController controller;

SpriteRenderer *renderer = nullptr;

Enums::Game game = Enums::Game::Pong;
std::vector<std::unique_ptr<GameObject>> *curr_objects = nullptr;

GLFWwindow *window;

std::optional<Mesh> _mesh;
void vertex_specification()
{
    std::vector<float> triangle{
        -0.5f, 0.5f, 0.f,
        -0.5f, -0.f, 0.f,
        0.f, 0.f, 0.0f};

    std::vector<float> vertices{
        0.5f, 0.5f, 0.0f,
        0.5f, -0.5f, 0.0f,
        -0.5f, -0.5f, 0.0f,
        -0.5f, 0.5f, 0.0f};

    std::vector<unsigned int> indices{
        0, 1, 3,
        1, 2, 3};

    std::vector<float> g_vertex_buffer_data = {
        -1.0f, -1.0f, -1.0f, // triangle 1 : begin
        -1.0f, -1.0f, 1.0f,
        -1.0f, 1.0f, 1.0f, // triangle 1 : end
        1.0f, 1.0f, -1.0f, // triangle 2 : begin
        -1.0f, -1.0f, -1.0f,
        -1.0f, 1.0f, -1.0f, // triangle 2 : end
        1.0f, -1.0f, 1.0f,
        -1.0f, -1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f, 1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f, 1.0f, 1.0f,
        -1.0f, 1.0f, -1.0f,
        1.0f, -1.0f, 1.0f,
        -1.0f, -1.0f, 1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 1.0f,
        1.0f, -1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f, 1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f, 1.0f, 1.0f,
        1.0f, -1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, -1.0f,
        -1.0f, 1.0f, -1.0f,
        1.0f, 1.0f, 1.0f,
        -1.0f, 1.0f, -1.0f,
        -1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
        -1.0f, 1.0f, 1.0f,
        1.0f, -1.0f, 1.0f};

    // One color for each vertex. They were generated randomly.
    std::vector<float> g_color_buffer_data = {
        0.583f, 0.771f, 0.014f,
        0.609f, 0.115f, 0.436f,
        0.327f, 0.483f, 0.844f,
        0.822f, 0.569f, 0.201f,
        0.435f, 0.602f, 0.223f,
        0.310f, 0.747f, 0.185f,
        0.597f, 0.770f, 0.761f,
        0.559f, 0.436f, 0.730f,
        0.359f, 0.583f, 0.152f,
        0.483f, 0.596f, 0.789f,
        0.559f, 0.861f, 0.639f,
        0.195f, 0.548f, 0.859f,
        0.014f, 0.184f, 0.576f,
        0.771f, 0.328f, 0.970f,
        0.406f, 0.615f, 0.116f,
        0.676f, 0.977f, 0.133f,
        0.971f, 0.572f, 0.833f,
        0.140f, 0.616f, 0.489f,
        0.997f, 0.513f, 0.064f,
        0.945f, 0.719f, 0.592f,
        0.543f, 0.021f, 0.978f,
        0.279f, 0.317f, 0.505f,
        0.167f, 0.620f, 0.077f,
        0.347f, 0.857f, 0.137f,
        0.055f, 0.953f, 0.042f,
        0.714f, 0.505f, 0.345f,
        0.783f, 0.290f, 0.734f,
        0.722f, 0.645f, 0.174f,
        0.302f, 0.455f, 0.848f,
        0.225f, 0.587f, 0.040f,
        0.517f, 0.713f, 0.338f,
        0.053f, 0.959f, 0.120f,
        0.393f, 0.621f, 0.362f,
        0.673f, 0.211f, 0.457f,
        0.820f, 0.883f, 0.371f,
        0.982f, 0.099f, 0.879f};

    _mesh = Mesh{g_vertex_buffer_data, std::nullopt, g_color_buffer_data};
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

void draw_imgui()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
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
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                    ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                    ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("AppWindow", nullptr, window_flags);

    ImGui::BeginChild("SidePanel", ImVec2(300.0f, 0.0f), true);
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
            sandbox.mouseInitialized = false;
            // curr_objects = &platform.objects;
            start();
        }
    }

    if (ImGui::CollapsingHeader("Game Objects"))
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

                    Texture2D texture = ResourceManager::getTexture(object->texture.c_str());

                    ImGui::Image(
                        (ImTextureID)(intptr_t)texture.ID,
                        ImVec2(128, 128));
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

    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("MainContent", ImVec2(0.0f, 0.0f), true);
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
            sandbox.show(_mesh.value(), deltaTime);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        int fbW, fbH;
        glfwGetFramebufferSize(window, &fbW, &fbH);
        glViewport(0, 0, fbW, fbH);

        ImGui::Image((ImTextureID)(intptr_t)gameTexture, avail, ImVec2(0, 1), ImVec2(1, 0));
    }

    ImGui::EndChild();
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

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(window);
}

void ui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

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

    ui();
    ma_engine_init(NULL, &engine);
}

void create_graphics_pipeline()
{
    ResourceManager::loadShader("../shaders/vert.glsl", "../shaders/frag.glsl", "base");
    ResourceManager::loadShader("../shaders/cube.vert.glsl", "../shaders/cube.frag.glsl", "cube");
}

void main_loop()
{
    Pong pong = Pong(_mesh.value());
    Breakout breakout = Breakout(_mesh.value());
    FlappyBird flappy = FlappyBird();
    Platformer platformer = Platformer();
    Sandbox sandbox = Sandbox();
    controller = PlayerController();

    while (!glfwWindowShouldClose(window))
    {
        InputHandler::processInput(window, game, &controller);
        glfwPollEvents();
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

int main()
{
    init_program();
    vertex_specification();
    create_graphics_pipeline();
    main_loop();
    clean_up();

    return 0;
}
