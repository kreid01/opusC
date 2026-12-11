#include "attack_editor.h"
#include <imgui.h>
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>
#include <cmath>

namespace Attacks
{
    void Editor::select(Library &library, const std::string &name)
    {
        selectedName = name;
        if (const Definition *definition = library.find(name))
        {
            draft = *definition;
            hasDraft = true;
        }
        else
            hasDraft = false;
    }

    void Editor::draw(Library &library, const std::vector<AssetEntry> &assets,
                      const VFX::Library &vfxLibrary)
    {
        if (!ImGui::Begin("Attack Editor"))
        {
            ImGui::End();
            return;
        }

        const char *selectedLabel = selectedName.empty() ? "Select an attack" : selectedName.c_str();
        if (ImGui::BeginCombo("Attack", selectedLabel))
        {
            for (const auto &[name, definition] : library.items())
            {
                (void)definition;
                if (ImGui::Selectable(name.c_str(), selectedName == name))
                    select(library, name);
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("+ New Attack"))
        {
            selectedName.clear();
            draft = Definition{};
            hasDraft = true;
            status.clear();
        }

        if (hasDraft)
        {
            ImGui::SeparatorText("Projectile Spread");
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputText("Name", &draft.name);
            ImGui::SetNextItemWidth(180.0f);
            ImGui::InputInt("Projectile Count", &draft.projectileCount);
            draft.projectileCount = std::clamp(draft.projectileCount, 1, 32);
            ImGui::SetNextItemWidth(180.0f);
            ImGui::DragFloat("Spread (degrees)", &draft.spreadDegrees, 1.0f, 0.0f, 360.0f, "%.0f");
            ImGui::SetNextItemWidth(180.0f);
            ImGui::DragFloat("Projectile Speed", &draft.projectileSpeed, 1.0f, 0.0f, 3000.0f, "%.1f");
            ImGui::SetNextItemWidth(180.0f);
            ImGui::DragFloat("Damage", &draft.damage, 0.1f, 0.0f, 1000.0f, "%.1f");
            ImGui::SetNextItemWidth(180.0f);
            ImGui::DragFloat("Hitbox Scale", &draft.hitboxScale, 0.01f, 0.01f, 2.0f, "%.2f");
            ImGui::SetNextItemWidth(180.0f);
            ImGui::DragFloat("Projectile Size", &draft.projectileSize, 1.0f, 1.0f, 512.0f, "%.1f");
            ImGui::SetNextItemWidth(240.0f);
            ImGui::DragFloat3("Spawn Offset (local)", &draft.spawnOffset.x, 0.1f, -1000.0f, 1000.0f, "%.1f");
            ImGui::SetItemTooltip("Offset from the enemy's center, rotated with the enemy. In 2D, Z is ignored.");
            ImGui::SetNextItemWidth(180.0f);
            ImGui::DragFloat("Cooldown", &draft.cooldown, 0.05f, 0.05f, 60.0f, "%.2f sec");
            ImGui::SetNextItemWidth(180.0f);
            ImGui::DragFloat("Lifetime", &draft.lifetime, 0.05f, 0.05f, 60.0f, "%.2f sec");

            const char *spriteLabel = draft.spriteAssetId.empty() ? "Colored cube / square" : draft.spriteAssetId.c_str();
            if (ImGui::BeginCombo("Projectile Sprite", spriteLabel))
            {
                if (ImGui::Selectable("Colored cube / square", draft.spriteAssetId.empty()))
                    draft.spriteAssetId.clear();
                for (const AssetEntry &asset : assets)
                {
                    if (asset.type != "sprite" || !asset.loaded)
                        continue;
                    if (ImGui::Selectable(asset.name.c_str(), draft.spriteAssetId == asset.id))
                        draft.spriteAssetId = asset.id;
                }
                ImGui::EndCombo();
            }
            if (ImGui::ColorEdit4("Projectile Tint", &draft.tint.x))
            {
            }

            const char *impactLabel = draft.impactVfx.empty() ? "None" : draft.impactVfx.c_str();
            if (ImGui::BeginCombo("VFX on Impact", impactLabel))
            {
                if (ImGui::Selectable("None", draft.impactVfx.empty()))
                    draft.impactVfx.clear();
                for (const auto &[name, preset] : vfxLibrary.presets())
                {
                    (void)preset;
                    if (ImGui::Selectable(name.c_str(), draft.impactVfx == name))
                        draft.impactVfx = name;
                }
                ImGui::EndCombo();
            }

            ImGui::Spacing();
            ImGui::TextDisabled("Preview: enemy-relative spawn point and %d projectiles in a %.0f° fan.",
                                draft.projectileCount, draft.spreadDegrees);
            const ImVec2 start = ImGui::GetCursorScreenPos();
            const float previewWidth = std::max(160.0f, ImGui::GetContentRegionAvail().x);
            const ImVec2 size(previewWidth, 132.0f);
            ImGui::InvisibleButton("AttackPatternPreview", size);
            ImDrawList *draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(start, ImVec2(start.x + size.x, start.y + size.y), IM_COL32(24, 24, 24, 255));
            const ImVec2 enemyCenter(start.x + 34.0f, start.y + size.y * 0.5f);
            draw->AddRectFilled(ImVec2(enemyCenter.x - 12.0f, enemyCenter.y - 21.0f),
                                ImVec2(enemyCenter.x + 12.0f, enemyCenter.y + 21.0f), IM_COL32(75, 95, 120, 255));
            draw->AddRect(ImVec2(enemyCenter.x - 12.0f, enemyCenter.y - 21.0f),
                          ImVec2(enemyCenter.x + 12.0f, enemyCenter.y + 21.0f), IM_COL32(150, 175, 205, 255));
            constexpr float offsetPixelsPerUnit = 5.0f;
            const ImVec2 origin(enemyCenter.x + draft.spawnOffset.x * offsetPixelsPerUnit,
                                enemyCenter.y - draft.spawnOffset.y * offsetPixelsPerUnit);
            draw->AddLine(enemyCenter, origin, IM_COL32(130, 150, 175, 255), 1.0f);
            draw->AddCircleFilled(origin, 5.0f, IM_COL32(255, 220, 80, 255));
            draw->AddText(ImVec2(start.x + 8.0f, start.y + 5.0f), IM_COL32(190, 200, 215, 255), "ENEMY");
            draw->AddText(ImVec2(start.x + 55.0f, start.y + 5.0f), IM_COL32(255, 220, 80, 255), "SPAWN");
            const float spread = glm::radians(std::clamp(draft.spreadDegrees, 0.0f, 360.0f));
            const int count = std::clamp(draft.projectileCount, 1, 32);
            const float rayLength = std::max(45.0f, std::min(110.0f, previewWidth - 90.0f));
            for (int i = 0; i < count; ++i)
            {
                const float t = count == 1 ? 0.5f : static_cast<float>(i) / static_cast<float>(count - 1);
                const float angle = (t - 0.5f) * spread;
                const ImVec2 end(origin.x + std::cos(angle) * rayLength,
                                 origin.y + std::sin(angle) * rayLength);
                const ImU32 color = ImGui::ColorConvertFloat4ToU32(
                    ImVec4(draft.tint.r, draft.tint.g, draft.tint.b, draft.tint.a));
                draw->AddLine(origin, end, color, 1.5f);
                draw->AddRectFilled(ImVec2(end.x - 4.0f, end.y - 4.0f),
                                    ImVec2(end.x + 4.0f, end.y + 4.0f), color);
            }

            if (ImGui::Button("Save Attack"))
            {
                std::string error;
                const std::string oldName = selectedName;
                if (library.save(draft, error))
                {
                    const std::string newName = draft.name;
                    if (!oldName.empty() && oldName != newName)
                    {
                        std::string ignored;
                        library.erase(oldName, ignored);
                    }
                    selectedName = newName;
                    status = "Attack saved.";
                }
                else
                    status = "Could not save attack: " + error;
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(selectedName.empty());
            if (ImGui::Button("Delete Attack"))
            {
                std::string error;
                if (library.erase(selectedName, error))
                {
                    selectedName.clear();
                    hasDraft = false;
                    status = "Attack deleted.";
                }
                else
                    status = "Could not delete attack: " + error;
            }
            ImGui::EndDisabled();
        }
        else
            ImGui::TextDisabled("Create an attack asset, then assign it to an enemy in Object Properties.");

        if (!status.empty())
            ImGui::TextDisabled("%s", status.c_str());
        ImGui::End();
    }
}
