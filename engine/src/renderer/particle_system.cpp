#include "renderer/particle_system.hpp"

ParticleSystem::ParticleSystem(EmitterProperties _emitterProps, bool isadditive) : _isAdditive(isadditive), _emitterProperties(_emitterProps){
    _particles.resize(MAX_PARTICLES);
    _stagingBuffer.reserve(MAX_PARTICLES);

    for(auto& p : _particles){
        p._remainingLife = 0.0F;
        p._cameraDistanceSq = -1.0F;
    }
}
