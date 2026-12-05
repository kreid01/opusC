#include "meshes.h"
#include <glm/glm.hpp>

class Sandbox
{
public:
    glm::vec3 position{0.0f, 0.0f, 5.0f};
    float horizontalAngle = 3.14f;
    float verticalAngle = 0.0f;
    float initialFoV = 45.0f;
    float speed = 3.0f;
    float mouseSpeed = 0.02f;
    bool mouseInitialized = false;

    void show(Mesh mesh, float deltaTime);
};
