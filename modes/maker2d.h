#pragma once

#include "maker_scene.h"
#include "sprite_renderer.h"
#include "vfx_library.h"
#include "vfx_renderer.h"
#include <glm/glm.hpp>
#include <memory>
#include <string>

class Maker2D : public MakerScene
{
public:
    glm::vec2 cameraPosition{0.0f};
    float zoom = 1.0f;
    bool mouseInitialized = false;
    float viewWidthPixels = 800.0f;
    float viewHeightPixels = 600.0f;
    std::unique_ptr<SpriteRenderer> spriteRenderer;
    VFX::Library *vfxLibrary = nullptr;
    std::unique_ptr<VFX::Renderer> vfxRenderer;

    Maker2D() { snapStep = 16.0f; }

    void show(float deltaTime);
    glm::vec2 world_position_from_viewport_point(glm::vec2 normalizedPoint, float aspect) const;
    void add_sprite(const std::string &assetId, glm::vec2 centerPosition);
    void add_vfx_instance(const VFX::Preset &preset, glm::vec2 centerPosition);
    void select_sprite_from_viewport_point(glm::vec2 normalizedPoint, float aspect);
    void manipulate_selected_sprite(float x, float y, float width, float height);
    void draw_hitbox_overlays(float x, float y, float width, float height);
};
