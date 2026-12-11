#include "maker_scene.h"
#include "prefab.h"
#include <imgui.h>
#include <ImGuizmo.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>

void MakerScene::add_game_object(std::unique_ptr<GameObject> object)
{
    objects().push_back(std::move(object));
    selected_object() = static_cast<int>(objects().size()) - 1;
    scene().dirty = true;
}

void MakerScene::queue_transient_vfx(const std::string &preset, const glm::vec3 &position,
                                     const glm::vec3 &scale)
{
    if (!preset.empty())
        transientVfx.push_back({preset, position, scale, 0.0f});
}

void MakerScene::delete_game_object(int index)
{
    if (index < 0 || index >= static_cast<int>(objects().size()))
        return;

    const std::string removedObjectId = objects()[index]->objectId;
    const std::string replacementParentId = objects()[index]->parentId;
    const bool parentOverridesAppearance = objects()[index]->overrideAppearance;
    const bool parentOverridesPhysics = objects()[index]->overridePhysics;
    const bool parentOverridesHealth = objects()[index]->overrideHealth;
    const bool parentOverridesAttacks = objects()[index]->overrideAttacks;
    for (const auto &object : objects())
    {
        if (object->parentId == removedObjectId)
        {
            const GameObject inherited = Prefabs::resolved_properties(scene(), *object);
            if (!object->overrideAppearance &&
                (replacementParentId.empty() || parentOverridesAppearance))
            {
                object->assetId = inherited.assetId;
                object->texture = inherited.texture;
                object->colour = inherited.colour;
                object->flipped = inherited.flipped;
                object->spriteUV = inherited.spriteUV;
                object->useSpriteUV = inherited.useSpriteUV;
                object->spriteAnimated = inherited.spriteAnimated;
                object->animationFrameWidth = inherited.animationFrameWidth;
                object->animationFrameHeight = inherited.animationFrameHeight;
                object->animationFrameRects = inherited.animationFrameRects;
                object->animationClips = inherited.animationClips;
                object->currentAnimation = inherited.currentAnimation;
                object->animationFrameCount = inherited.animationFrameCount;
                object->animationStartFrame = inherited.animationStartFrame;
                object->animationColumns = inherited.animationColumns;
                object->animationMargin = inherited.animationMargin;
                object->animationSpacing = inherited.animationSpacing;
                object->animationFPS = inherited.animationFPS;
                object->animationLoop = inherited.animationLoop;
                object->animationElapsed = inherited.animationElapsed;
                object->overrideAppearance = true;
            }
            if (!object->overridePhysics && (replacementParentId.empty() || parentOverridesPhysics))
            {
                object->hitbox = inherited.hitbox;
                object->showhitbox = inherited.showhitbox;
                object->gravity = inherited.gravity;
                object->rigidBody = inherited.rigidBody;
                object->overridePhysics = true;
            }
            if (!object->overrideHealth && (replacementParentId.empty() || parentOverridesHealth))
            {
                object->health = inherited.health;
                object->hitVfxPreset = inherited.hitVfxPreset;
                object->deathVfxPreset = inherited.deathVfxPreset;
                object->overrideHealth = true;
            }
            if (!object->overrideAttacks && (replacementParentId.empty() || parentOverridesAttacks))
            {
                object->attackIds = inherited.attackIds;
                object->overrideAttacks = true;
            }
            if (object->scriptName.empty())
                object->scriptName = Prefabs::resolved_script_name(scene(), *object);
            object->parentId = replacementParentId;
            scene().dirty = true;
        }
    }
    objects().erase(objects().begin() + index);
    scene().dirty = true;
    if (objects().empty())
        selected_object() = -1;
    else if (selected_object() == index)
        selected_object() = std::min(index, static_cast<int>(objects().size()) - 1);
    else if (selected_object() > index)
        --selected_object();
}

void MakerScene::manipulate_selected_object(float x, float y, float width, float height,
                                           const glm::mat4 &view, const glm::mat4 &projection,
                                           bool planar)
{
    if (selected_object() < 0 || selected_object() >= static_cast<int>(objects().size()) ||
        width <= 0.0f || height <= 0.0f)
        return;

    GameObject &object = *objects()[selected_object()];
    const GameObject effective = Prefabs::resolved_properties(scene(), object);
    if (transformTool == MakerTransformTool::Hitbox)
    {
        if (!effective.showhitbox || (!object.parentId.empty() && !object.overridePhysics))
            return;

        const glm::vec3 objectCenter = planar
            ? glm::vec3(object._position.x + object._scale.x * 0.5f,
                        object._position.y + object._scale.y * 0.5f, object._position.z)
            : object._position;
        glm::mat4 rotation(1.0f);
        if (planar)
            rotation = glm::rotate(rotation, glm::radians(object.rotate), glm::vec3(0.0f, 0.0f, 1.0f));
        else
        {
            rotation = glm::rotate(rotation, object.rotation3D.x, glm::vec3(1.0f, 0.0f, 0.0f));
            rotation = glm::rotate(rotation, object.rotation3D.y, glm::vec3(0.0f, 1.0f, 0.0f));
            rotation = glm::rotate(rotation, object.rotation3D.z, glm::vec3(0.0f, 0.0f, 1.0f));
        }
        const float size = std::max(0.001f, std::abs(object.hitbox.w));
        glm::mat4 hitboxModel = glm::translate(glm::mat4(1.0f), objectCenter);
        hitboxModel *= rotation;
        hitboxModel = glm::translate(hitboxModel, glm::vec3(object.hitbox));
        hitboxModel = glm::scale(hitboxModel, planar
            ? glm::vec3(std::abs(object._scale.x) * size, std::abs(object._scale.y) * size, 1.0f)
            : glm::abs(object._scale) * size);

        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(x, y, width, height);
        ImGuizmo::SetOrthographic(planar);
        const ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE | ImGuizmo::SCALEU;
        float snap[3] = {snapStep, snapStep, snapStep};
        if (!ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection), operation,
                                  ImGuizmo::WORLD, glm::value_ptr(hitboxModel), nullptr,
                                  snappingEnabled ? snap : nullptr))
            return;

        float translation[3], rotationDegrees[3], scale[3];
        ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(hitboxModel), translation,
                                               rotationDegrees, scale);
        const glm::vec3 worldOffset = glm::vec3(translation[0], translation[1], translation[2]) - objectCenter;
        object.hitbox.x = (glm::inverse(rotation) * glm::vec4(worldOffset, 0.0f)).x;
        object.hitbox.y = (glm::inverse(rotation) * glm::vec4(worldOffset, 0.0f)).y;
        object.hitbox.z = (glm::inverse(rotation) * glm::vec4(worldOffset, 0.0f)).z;
        float ratios = 0.0f;
        int ratioCount = 0;
        const glm::vec3 objectScale = glm::abs(object._scale);
        for (int axis = 0; axis < (planar ? 2 : 3); ++axis)
        {
            if (objectScale[axis] > 0.0001f)
            {
                ratios += std::abs(scale[axis]) / objectScale[axis];
                ++ratioCount;
            }
        }
        if (ratioCount > 0)
            object.hitbox.w = std::max(0.001f, ratios / static_cast<float>(ratioCount));
        scene().dirty = true;
        return;
    }

    glm::mat4 model(1.0f);
    if (planar)
    {
        const glm::vec3 center(object._position.x + object._scale.x * 0.5f,
                               object._position.y + object._scale.y * 0.5f, object._position.z);
        model = glm::translate(model, center);
        model = glm::rotate(model, glm::radians(object.rotate), glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::scale(model, glm::vec3(object._scale.x, object._scale.y, 1.0f));
    }
    else
    {
        model = glm::translate(model, object._position);
        model = glm::rotate(model, object.rotation3D.x, glm::vec3(1.0f, 0.0f, 0.0f));
        model = glm::rotate(model, object.rotation3D.y, glm::vec3(0.0f, 1.0f, 0.0f));
        model = glm::rotate(model, object.rotation3D.z, glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::scale(model, object._scale);
    }

    // Keep gizmo rendering and hit testing associated with the Viewport window.
    // The gizmo is submitted after the viewport image, so it remains on top of
    // the rendered scene while using the same window bounds for interaction.
    ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
    ImGuizmo::SetRect(x, y, width, height);
    ImGuizmo::SetOrthographic(planar);
    ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE;
    if (transformTool == MakerTransformTool::Rotate)
        operation = planar ? ImGuizmo::ROTATE_Z : ImGuizmo::ROTATE;
    else if (transformTool == MakerTransformTool::Scale)
        operation = planar ? ImGuizmo::SCALEU : ImGuizmo::SCALE;
    else if (planar)
        operation = ImGuizmo::TRANSLATE_X | ImGuizmo::TRANSLATE_Y;

    float snap[3] = {snapStep, snapStep, snapStep};
    if (transformTool == MakerTransformTool::Rotate)
        snap[0] = snap[1] = snap[2] = 15.0f;
    else if (transformTool == MakerTransformTool::Scale)
        snap[0] = snap[1] = snap[2] = 0.1f;

    if (!ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection), operation,
                              ImGuizmo::WORLD, glm::value_ptr(model), nullptr,
                              snappingEnabled ? snap : nullptr))
        return;

    scene().dirty = true;

    float translation[3];
    float rotationDegrees[3];
    float scale[3];
    ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(model), translation, rotationDegrees, scale);
    if (planar)
    {
        object._scale.x = scale[0];
        object._scale.y = scale[1];
        object._position.x = translation[0] - object._scale.x * 0.5f;
        object._position.y = translation[1] - object._scale.y * 0.5f;
        object.rotate = rotationDegrees[2];
    }
    else
    {
        object._position = glm::vec3(translation[0], translation[1], translation[2]);
        object.rotation3D = glm::radians(glm::vec3(rotationDegrees[0], rotationDegrees[1], rotationDegrees[2]));
        object._scale = glm::vec3(scale[0], scale[1], scale[2]);
    }
}

void MakerScene::draw_hitbox_overlays(float x, float y, float width, float height,
                                      const glm::mat4 &view, const glm::mat4 &projection,
                                      bool planar)
{
    if (width <= 0.0f || height <= 0.0f)
        return;

    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(ImVec2(x, y), ImVec2(x + width, y + height), true);
    const ImU32 fillColor = IM_COL32(25, 235, 90, 38);
    const ImU32 lineColor = IM_COL32(40, 255, 105, 220);

    auto projectPoint = [&](const glm::vec3 &point, ImVec2 &screenPoint)
    {
        const glm::vec4 clip = projection * view * glm::vec4(point, 1.0f);
        if (clip.w <= 0.0001f)
            return false;
        const glm::vec3 ndc = glm::vec3(clip) / clip.w;
        screenPoint = ImVec2(x + (ndc.x * 0.5f + 0.5f) * width,
                             y + (0.5f - ndc.y * 0.5f) * height);
        return true;
    };

    for (const auto &objectPointer : objects())
    {
        const GameObject &object = *objectPointer;
        const GameObject properties = Prefabs::resolved_properties(scene(), object);
        const bool isSelectedHitbox = selected_object() >= 0 &&
                                      selected_object() < static_cast<int>(objects().size()) &&
                                      objects()[selected_object()].get() == objectPointer.get() &&
                                      transformTool == MakerTransformTool::Hitbox;
        if (!properties.showhitbox && !isSelectedHitbox)
            continue;

        const float sizeMultiplier = std::abs(properties.hitbox.w);
        if (sizeMultiplier <= 0.0001f)
            continue;

        if (planar)
        {
            const glm::vec3 center(object._position.x + object._scale.x * 0.5f,
                                   object._position.y + object._scale.y * 0.5f,
                                   object._position.z);
            glm::mat4 transform(1.0f);
            transform = glm::translate(transform, center);
            transform = glm::rotate(transform, glm::radians(object.rotate), glm::vec3(0.0f, 0.0f, 1.0f));
            transform = glm::translate(transform, glm::vec3(properties.hitbox));
            transform = glm::scale(transform, glm::vec3(
                std::abs(object._scale.x) * sizeMultiplier,
                std::abs(object._scale.y) * sizeMultiplier,
                1.0f));

            const glm::vec3 localCorners[] = {
                {-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f},
                {1.0f, 1.0f, 0.0f}, {-1.0f, 1.0f, 0.0f}};
            ImVec2 corners[4];
            bool visible = true;
            for (int i = 0; i < 4; ++i)
            {
                const glm::vec4 world = transform * glm::vec4(localCorners[i], 1.0f);
                visible &= projectPoint(glm::vec3(world), corners[i]);
            }
            if (visible)
            {
                draw->AddConvexPolyFilled(corners, 4, fillColor);
                for (int i = 0; i < 4; ++i)
                    draw->AddLine(corners[i], corners[(i + 1) % 4], lineColor, 2.0f);
            }
            continue;
        }

        glm::mat4 transform(1.0f);
        transform = glm::translate(transform, object._position);
        transform = glm::rotate(transform, object.rotation3D.x, glm::vec3(1.0f, 0.0f, 0.0f));
        transform = glm::rotate(transform, object.rotation3D.y, glm::vec3(0.0f, 1.0f, 0.0f));
        transform = glm::rotate(transform, object.rotation3D.z, glm::vec3(0.0f, 0.0f, 1.0f));
        transform = glm::translate(transform, glm::vec3(properties.hitbox));
        transform = glm::scale(transform, glm::abs(object._scale) * sizeMultiplier);

        const glm::vec3 localCorners[] = {
            {-1.0f, -1.0f, -1.0f}, {1.0f, -1.0f, -1.0f},
            {1.0f, 1.0f, -1.0f}, {-1.0f, 1.0f, -1.0f},
            {-1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, 1.0f},
            {1.0f, 1.0f, 1.0f}, {-1.0f, 1.0f, 1.0f}};
        ImVec2 corners[8];
        bool visible = true;
        for (int i = 0; i < 8; ++i)
        {
            const glm::vec4 world = transform * glm::vec4(localCorners[i], 1.0f);
            visible &= projectPoint(glm::vec3(world), corners[i]);
        }
        if (!visible)
            continue;

        constexpr int faces[6][4] = {
            {0, 1, 2, 3}, {4, 7, 6, 5}, {0, 4, 5, 1},
            {3, 2, 6, 7}, {0, 3, 7, 4}, {1, 5, 6, 2}};
        for (const auto &face : faces)
        {
            ImVec2 polygon[4] = {corners[face[0]], corners[face[1]], corners[face[2]], corners[face[3]]};
            draw->AddConvexPolyFilled(polygon, 4, fillColor);
        }
        constexpr int edges[12][2] = {
            {0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
            {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
        for (const auto &edge : edges)
            draw->AddLine(corners[edge[0]], corners[edge[1]], lineColor, 2.0f);
    }
    draw->PopClipRect();
}
