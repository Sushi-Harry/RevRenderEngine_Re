#pragma once

class Scene;
class ResourceManager;
class RenderSystem;
struct VXGISettings;

#include <string>
class SceneSerializer{
public:
    static bool Save(
        const std::string& filepath,
        Scene& scene,
        const ResourceManager& res_mgr,
        const VXGISettings& vxgiConfig
    );

    static bool Load(
        const std::string& filepath,
        Scene& scene,
        ResourceManager& res_mgr,
        RenderSystem& renderSystem
    );
};
