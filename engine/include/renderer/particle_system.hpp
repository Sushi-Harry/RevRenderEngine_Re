#pragma once
// #include "ecs/components.hpp"
#include "renderer/camera.hpp"
#include <string>
// #include "renderer/renderer.hpp"

// Particles for the particle system - Man it's been like half a year since i worked on this project.
// Starting with something easy
struct Particle{
    glm::vec3 _position, _speed;
    glm::vec4 _color;
    float _size, _angle, _weight;

    float _remainingLife;
    float _maxLife;

    float _cameraDistanceSq;

    bool operator<(const Particle &other) const {
        return this->_cameraDistanceSq > other._cameraDistanceSq;
    }
};

// Data that the GPU needs
struct ParticleInstanceData{
    glm::vec3 _position;
    glm::vec4 _color;
    float _size, _angle;
};

struct EmitterProperties{
    float _spawnRate; // particles spawned per second
    glm::vec4 _startColor, _endColor;
    float _lifetime;
    float _gravity;
};

struct ParticleSystemDesc {
    std::string name = "Particle Emitter";
    glm::vec3 position = {0.0f, 0.0f, 0.0f};
    EmitterProperties props{};
    uint32_t shader_id = 0;
    bool additive = false;
    int max_particles = 1000;
};

class ParticleSystem{
public:
    ParticleSystem(const EmitterProperties& emitterProps, const glm::vec3& position, uint32_t shaderid, bool additive = false, int maxParticles = 1000);
    ~ParticleSystem() = default;

    void Emit();
    void Update(float dt, const glm::vec3& cameraPos, const glm::vec3& emitterPos);

    const std::vector<ParticleInstanceData>& GetStagingBuffer() const { return this->_stagingBuffer; }
    bool IsAdditive() const { return _isAdditive; }
    void SetAdditive(bool additive) { _isAdditive = additive; }
    const EmitterProperties& GetEmitterProperties() const { return _emitterProperties; }
    EmitterProperties& GetEmitterProperties() { return _emitterProperties; }

    const glm::vec3& GetPosition() const { return this->_position; }
    uint32_t GetShaderID() const { return this->_shader_id; }

private:
    void EmitOne(const glm::vec3& origin);
    int FindUnusedParticle();

    int _maxParticles;
    bool _isAdditive = false;
    int _lastUsedParticle = 0;
    float _emissionAccumulator = 0.0F;
    uint32_t _shader_id;

    EmitterProperties _emitterProperties{};
    std::vector<Particle> _particles;
    std::vector<ParticleInstanceData> _stagingBuffer;
    glm::vec3 _position;
};
