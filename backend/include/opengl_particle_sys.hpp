#pragma once

#include "renderer/particle_system.hpp"
#include "renderer/renderer.hpp"

class opengl_particle_renderer : public ParticleRenderer{
public:
    opengl_particle_renderer(int maxParticles);
    void SetParticleShader(const std::shared_ptr<Shader>& _shader) override;
    void Init(int maxParticles) override;
    void BeginParticleRendering(const Camera3D& cam) override;
    void DrawParticles(const std::vector<ParticleInstanceData>& instances, bool additive = false) override;
    void EndParticleRendering() override;

private:
    int MAX_PARTICLES;
    uint32_t _quadVAO,_quadVBO,_instanceVBO;
    std::shared_ptr<Shader> _particleShader;
};
