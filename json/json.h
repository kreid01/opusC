#pragma once

#include <nlohmann/json.hpp>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using json = nlohmann::json;

struct ModelAssetEntry
{
    std::string id;
    std::string name;
    std::string path;
    bool loaded = false;
    std::string error;
};

class Json
{
public:
    static std::vector<ModelAssetEntry> load_model_assets(const std::string &filePath = "assets.json")
    {
        std::ifstream file(filePath);
        if (!file.is_open())
            return {};

        json data = json::parse(file);
        std::vector<ModelAssetEntry> assets;

        if (!data.contains("models") || !data["models"].is_array())
            return assets;

        for (const auto &item : data["models"])
        {
            ModelAssetEntry asset;
            asset.id = item.value("id", std::string{});
            asset.name = item.value("name", std::string{});
            asset.path = item.value("path", std::string{});
            if (!asset.id.empty() && !asset.path.empty())
                assets.push_back(std::move(asset));
        }

        return assets;
    }

    static void save_model_assets(
        const std::vector<ModelAssetEntry> &assets,
        const std::string &filePath = "assets.json")
    {
        json data;
        data["models"] = json::array();
        for (const ModelAssetEntry &asset : assets)
        {
            data["models"].push_back({
                {"id", asset.id},
                {"name", asset.name},
                {"path", asset.path}});
        }

        std::ofstream file(filePath, std::ios::trunc);
        if (!file.is_open())
            throw std::runtime_error("Could not write " + filePath);
        file << data.dump(4);
    }

};
