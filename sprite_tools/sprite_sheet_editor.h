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
    enum class Workspace
    {
        TileMap,
        Animation
    };

    Workspace workspace = Workspace::TileMap;
    std::string sheetAssetId;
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

    void draw_sheet_preview(const AssetEntry &asset, const Texture2D &texture, int columns, int rows);
    void draw_tilemap_canvas(const Texture2D &texture, int columns, int rows);
    void save_tilemap(const AssetEntry &asset);
    void save_animation(const AssetEntry &asset, int columns, int rows);
    void add_tilemap_to_scene(Maker2D &maker, const AssetEntry &asset, int columns, int rows);
    void add_animation_to_scene(Maker2D &maker, const AssetEntry &asset, int columns, int rows);
};
