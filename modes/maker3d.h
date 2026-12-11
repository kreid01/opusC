#include "maker_scene.h"
#include "vfx_library.h"
#include "vfx_renderer.h"
#include <glm/glm.hpp>
#include <memory>
#include <string>

class Maker3D : public MakerScene
{
public:
    glm::vec3 position{0.0f, 1.4f, 5.0f};
    float horizontalAngle = 3.14f;
    float verticalAngle = -0.27f;
    float initialFoV = 45.0f;
    float speed = 3.0f;
    float mouseSpeed = 0.02f;
    bool mouseInitialized = false;
    VFX::Library *vfxLibrary = nullptr;
    std::unique_ptr<VFX::Renderer> vfxRenderer;
    void show(float deltaTime, bool allowMouseLook, float effectDeltaTime = -1.0f,
              bool allowCameraNavigation = true);
    glm::vec3 world_position_from_viewport_point(glm::vec2 normalizedPoint, float aspect) const;
    void add_model_instance(const std::string &assetId, glm::vec3 position);
    void add_vfx_instance(const VFX::Preset &preset, glm::vec3 position);
    void select_model_from_viewport_point(glm::vec2 normalizedPoint, float aspect);
    void manipulate_selected_model(float x, float y, float width, float height);
    void draw_hitbox_overlays(float x, float y, float width, float height);
};
