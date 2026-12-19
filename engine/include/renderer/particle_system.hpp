#pragma once
#include "ecs/components.hpp"
#include "renderer/camera.hpp"
#include "renderer/renderer.hpp"

class ParticleSystem{
public:
    ParticleSystem(const EmitterProperties& emitterProps, const glm::vec3& position, bool additive = false, int maxParticles = 1000);
    ~ParticleSystem() = default;

    void Emit();
    void Update(float dt, const glm::vec3& cameraPos, const glm::vec3& emitterPos);
    // void Render(const Camera3D& cam);

    const std::vector<ParticleInstanceData>& GetStagingBuffer() const { return this->_stagingBuffer; }
    bool IsAdditive() const { return _isAdditive; }
    void SetAdditive(bool additive) { _isAdditive = additive;
    }
    const EmitterProperties& GetEmitterProperties() const { return _emitterProperties; }
    EmitterProperties& GetEmitterProperties() { return _emitterProperties; }

    const glm::vec3& GetPosition() const { return this->_position; }

private:
    void EmitOne(const glm::vec3& origin);
    int FindUnusedParticle();

    int _maxParticles;
    bool _isAdditive = false;;
    int _lastUsedParticle = 0;
    float _emissionAccumulator = 0.0F;

    EmitterProperties _emitterProperties{};
    std::vector<Particle> _particles;
    std::vector<ParticleInstanceData> _stagingBuffer;
    glm::vec3 _position;
};
