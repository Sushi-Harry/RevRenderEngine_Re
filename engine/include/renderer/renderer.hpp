#pragma once

#include "renderer/camera.hpp"
#include "renderer/render_calls.hpp"
#include "renderer/shader.hpp"
#include "core/resource_manager.hpp"

class Renderer{
public:
    static void Init();
    static void Shutdown();

    static void onWindowResize(uint32_t width, uint32_t height);

    static void BeginScene(Camera3D& cam);
    static void EndScene();
private:

};

class ParticleRenderer{
public:
    virtual void Init(int maxParticles) = 0;
    virtual void BeginParticleRendering(const Camera3D& cam) = 0;
    virtual void EndParticleRendering() = 0;
    virtual void DrawParticles(const std::vector<ParticleInstanceData>& instances, bool additive = false) = 0;
    virtual void SetParticleShader(const std::shared_ptr<Shader>& _shader) = 0;
    static std::unique_ptr<ParticleRenderer> Create(int maxParticles);
};
