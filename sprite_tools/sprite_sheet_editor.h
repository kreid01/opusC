#pragma once

#include "json.h"
#include "maker2d.h"
#include <filesystem>
#include <string>
#include <vector>

class SpriteSheetEditor
{
public:
    void draw(Maker2D &maker, std::vector<AssetEntry> &assets,
              const std::filesystem::path &projectDirectory, bool canAddToScene, float deltaTime);

private:
    struct FrameRect
    {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };
    enum class Workspace
    {
        TileMap,
        Animation
    };

    Workspace workspace = Workspace::TileMap;
    std::string sheetAssetId;
    std::string originalSheetAssetId;
    std::string processedSheetAssetId;
    std::filesystem::path projectDirectory;
    std::string outputName = "New Sprite Asset";
    int frameWidth = 16;
    int frameHeight = 16;
    int margin = 0;
    int spacing = 0;
    int selectedFrame = 0;
    int mapWidth = 16;
    int mapHeight = 12;
    int previousMapWidth = 16;
    int previousMapHeight = 12;
    std::vector<int> mapCells = std::vector<int>(16 * 12, -1);
    int animationFrameCount = 4;
    float animationFPS = 8.0f;
    bool animationLoop = true;
    bool previewPlaying = true;
    float previewElapsed = 0.0f;
    bool manualFrameMode = false;
    std::vector<FrameRect> manualFrames;
    int selectedManualFrame = -1;
    bool selectingManualFrame = false;
    glm::ivec2 manualSelectionStart{0};
    glm::ivec2 manualSelectionCurrent{0};
    int whiteTolerance = 18;
    int edgeFeather = 40;

    void draw_sheet_preview(const AssetEntry &asset, const Texture2D &texture, int columns, int rows);
    void draw_manual_sheet_preview(const Texture2D &texture);
    void draw_tilemap_canvas(const Texture2D &texture, int columns, int rows);
    std::string remove_white_background(const AssetEntry &asset, std::vector<AssetEntry> &assets);
    void save_tilemap(const AssetEntry &asset);
    void save_animation(const AssetEntry &asset, int columns, int rows);
    void save_manual_animation(const AssetEntry &asset);
    void add_tilemap_to_scene(Maker2D &maker, const AssetEntry &asset, int columns, int rows);
    void add_animation_to_scene(Maker2D &maker, const AssetEntry &asset, int columns, int rows);
    void add_manual_animation_to_scene(Maker2D &maker, const AssetEntry &asset);
    SpriteAnimationClip make_grid_clip(const AssetEntry &asset, int columns) const;
    SpriteAnimationClip make_manual_clip(const AssetEntry &asset) const;
    void add_clip_to_selected_object(Maker2D &maker, const SpriteAnimationClip &clip);
};
