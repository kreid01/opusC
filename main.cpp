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

#include "miniaudio.h"
#include "object.h"
#include "shader.h"
#include "pong.h"
#include "breakout.h"
#include "resource_manager.h"
#include "flappy.h"

double timeElapsed = glfwGetTime();
float deltaTime = 0;

ma_engine engine;
PlayerController controller;

enum Game
{
    GPong,
    GBreakout,
    Flappy
};

Game game = Game::GPong;

void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    glViewport(0, 0, width, height);
}

void processPongInput(GLFWwindow *window)
{
}

void processInput(GLFWwindow *window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (!game)
    {
        return;
    }

    if (game == Game::GPong)
    {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        {
            controller.p1_move(true);
            return;
        }

        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        {
            controller.p1_move(false);
            return;
        }

        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
        {
            controller.p2_move(true);
            return;
        }

        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
        {
            controller.p2_move(false);
            return;
        }
    }
    else if (game == Game::GBreakout)
    {
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        {
            controller.p1_move(true);
            return;
        }

        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        {
            controller.p1_move(false);
            return;
        }

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        {
            controller.fire();
            return;
        }
    }
    else if (game == Game::Flappy)
    {
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
        {
            controller.p1_move(true);
            return;
        }
    }

    controller.clear_move();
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

void tick(Pong &pong, Breakout &breakout, FlappyBird &flappy_bird)
{
    double currentTime = glfwGetTime();
    deltaTime = currentTime - timeElapsed;
    timeElapsed = currentTime;

    if (deltaTime > 0.1)
        deltaTime = 0.1;

    clear();
    draw_imgui();

    if (started)
    {
        if (game == Game::GPong)
        {
            pong.play(deltaTime, controller);
        }
        else if (game == Game::GBreakout)
        {
            breakout.play(deltaTime, controller);
        }
        else if (game == Game::Flappy)
        {
            flappy_bird.play(deltaTime, controller);
        }
    }
    else
    {
        ImGui::Begin("Options");
        if (ImGui::Button("pong"))
        {
            game = Game::GPong;
            start();
        }

        ImGui::SameLine();

        if (ImGui::Button("breakout"))
        {
            game = Game::GBreakout;
            start();
        }
        ImGui::SameLine();

        if (ImGui::Button("flappy bird"))
        {
            game = Game::Flappy;
            start();
        }
        ImGui::SameLine();

        ImGui::End();
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

GLFWwindow *window;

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

    window = glfwCreateWindow(800, 600, "OpusC", NULL, NULL);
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

    _mesh = Mesh{vertices, indices};
}

void create_graphics_pipeline()
{
    ResourceManager::loadShader("../shaders/vert.glsl", "../shaders/frag.glsl", "base");
}

void main_loop()
{
    Pong pong = Pong(_mesh.value());
    Breakout breakout = Breakout(_mesh.value());
    FlappyBird flappy = FlappyBird();
    controller = PlayerController();

    while (!glfwWindowShouldClose(window))
    {
        processInput(window);

        glfwSwapBuffers(window);
        glfwPollEvents();

        tick(pong, breakout, flappy);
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
