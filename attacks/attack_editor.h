#pragma once

#include "attack_library.h"
#include "json.h"
#include "vfx_library.h"
#include <string>
#include <vector>

namespace Attacks
{
    class Editor
    {
    public:
        void draw(Library &library, const std::vector<AssetEntry> &assets,
                  const VFX::Library &vfxLibrary);

    private:
        std::string selectedName;
        Definition draft;
        bool hasDraft = false;
        std::string status;
        void select(Library &library, const std::string &name);
    };
}
