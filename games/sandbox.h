#include "object.h"
#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

enum class SandboxTransformTool
{
    Translate,
    Rotate,
    Scale
};

class Sandbox
{
public:
    glm::vec3 position{0.0f, 1.4f, 5.0f};
    float horizontalAngle = 3.14f;
    float verticalAngle = -0.27f;
    float initialFoV = 45.0f;
    float speed = 3.0f;
    float mouseSpeed = 0.02f;
    bool mouseInitialized = false;
    int selectedInstance = -1;
    SandboxTransformTool transformTool = SandboxTransformTool::Translate;
    bool snappingEnabled = false;
    float translationSnap = 1.0f;
    std::vector<std::unique_ptr<GameObject>> gameObjects;

    void show(float deltaTime);
    glm::vec3 world_position_from_viewport_point(glm::vec2 normalizedPoint, float aspect) const;
    void add_model_instance(const std::string &assetId, glm::vec3 position);
    void select_model_from_viewport_point(glm::vec2 normalizedPoint, float aspect);
    void manipulate_selected_model(float x, float y, float width, float height);
};
