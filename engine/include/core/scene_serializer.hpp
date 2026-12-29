#pragma once

#include "renderer/postprocessing.hpp"
#include "renderer/skybox.hpp"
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
        const VXGISettings& vxgiConfig,
        const Skybox* skybox = nullptr,
        const PostProcessingSystem* pp_sys = nullptr
    );

    static bool Load(
        const std::string& filepath,
        Scene& scene,
        ResourceManager& res_mgr,
        RenderSystem& renderSystem,
        Skybox* skybox = nullptr,
        PostProcessingSystem* pp_sys = nullptr
    );
};
