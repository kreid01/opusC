#pragma once

#include <glm/glm.hpp>
#include <string>

enum class UIElementType
{
    Image,
    Text
};

inline const char *ui_element_type_name(UIElementType type)
{
    switch (type)
    {
    case UIElementType::Image:
        return "image";
    case UIElementType::Text:
        return "text";
    }
    return "text";
}

inline UIElementType ui_element_type_from_name(const std::string &name)
{
    if (name == "image")
        return UIElementType::Image;
    return UIElementType::Text;
}

struct UIElement
{
    std::string id;
    std::string name;
    UIElementType type = UIElementType::Text;
    std::string text;
    std::string assetId;
    glm::vec2 position{0.4f, 0.4f};
    glm::vec2 size{0.2f, 0.1f};
    glm::vec4 color{0.2f, 0.2f, 0.2f, 1.0f};
    glm::vec4 textColor{1.0f};
    float fontSize = 28.0f;
    int zOrder = 0;
    bool visible = true;
    bool enabled = true;
    bool clickable = true;
};
