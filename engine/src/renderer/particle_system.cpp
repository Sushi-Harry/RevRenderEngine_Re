#include "renderer/particle_system.hpp"
#include "core/utilities.hpp"

ParticleSystem::ParticleSystem(const EmitterProperties& emitterProps, const glm::vec3& position, uint32_t shaderid, bool additive, int maxParticles) : _position(position){
    _maxParticles = maxParticles;
    _isAdditive = additive;
    _emitterProperties = emitterProps;
    _shader_id = shaderid;

    _particles.resize(_maxParticles);
    _stagingBuffer.reserve(_maxParticles);

    for(auto& p : _particles){
        p._remainingLife = 0.0F;
        p._cameraDistanceSq = -1.0F;
    }
}

int ParticleSystem::FindUnusedParticle(){
    for(int i = _lastUsedParticle; i < _maxParticles; i++){
        if(_particles[i]._remainingLife <= 0.0F){
            _lastUsedParticle = i;
            return i;
        }
    }
    for(int i = 0; i < _lastUsedParticle; i++){
        if(_particles[i]._remainingLife <= 0.0F){
            _lastUsedParticle = i;
            return i;
        }
    }

    _lastUsedParticle = 0;
    return 0;
}

void ParticleSystem::EmitOne(const glm::vec3 &origin){
    int idx = FindUnusedParticle();
    Particle& p = _particles[idx];
    p = {
        origin,
        glm::vec3(RandomFloat() * 1.2f, 2.5f + RandomFloat() * 0.8f, RandomFloat() * 1.2f),
        _emitterProperties._startColor,
        0.35F,
        RandomFloat() * 3.14159F,
        1.0F,
        _emitterProperties._lifetime,
        _emitterProperties._lifetime
    };
}

void ParticleSystem::Update(float dt, const glm::vec3 &cameraPos, const glm::vec3 &emitterPos){
    // This is for preventing stalling at higher fps
    _emissionAccumulator+=_emitterProperties._spawnRate * dt;
    while(_emissionAccumulator >= 1.0F){
        EmitOne(emitterPos);
        _emissionAccumulator -= 1.0F;
    }

    // Updates the position and color and stuff for the particles
    for(auto& p : _particles){
        if(p._remainingLife <= 0.0F){
            p._cameraDistanceSq = -1.0F;
            continue;
        }
        p._remainingLife -= dt;
        if(p._remainingLife <= 0.0F){
            p._cameraDistanceSq = -1.0F;
            continue;
        }

        p._speed.y -= _emitterProperties._gravity * p._weight * dt;
        p._position += p._speed * dt;

        float age = 1.0F - (p._remainingLife / p._maxLife);
        p._color = glm::mix(_emitterProperties._startColor, _emitterProperties._endColor, age);
        glm::vec3 diff = p._position - cameraPos;
        p._cameraDistanceSq = glm::dot(diff, diff);
    }

    // Sorting back to front for alpha blending
    if(!_isAdditive){
        std::sort(_particles.begin(), _particles.end());
    }

    // Putting the alive particles into the staging buffer for passing it to the rendering system
    _stagingBuffer.clear();
    for(const auto& p : _particles){
        if(p._remainingLife <= 0.0F){
            // Since dead particles are all at the end of the array, if one of them is encountered we can just break the loop since we won't find any alive particles after that point
            if(!_isAdditive) break;
            continue;
        }

        _stagingBuffer.push_back({
            p._position,
            p._color,
            p._size,
            p._angle,
        });
    }
}
