#include "glad/glad.h"

#include "../include/opengl_particle_sys.hpp"
#include <memory>

#define CHECK_GL(msg) { \
    GLenum err; \
    while ((err = glGetError()) != GL_NO_ERROR) \
        std::cout << "[GL ERROR] " << msg << " -> 0x" << std::hex << err << std::dec << "\n"; \
}

std::unique_ptr<ParticleRenderer> ParticleRenderer::Create(int maxParticles){
    return std::make_unique<opengl_particle_renderer>(maxParticles);
}

opengl_particle_renderer::opengl_particle_renderer(int maxParticles){
    _particleShader = nullptr;
    Init(maxParticles);
}

void opengl_particle_renderer::SetParticleShader(const std::shared_ptr<Shader>& _shader){
    this->_particleShader = _shader;
}

void opengl_particle_renderer::Init(int maxParticles){
    constexpr float quadVertices[] = {
        -0.5f, -0.5f,  0.0f, 0.0f,
         0.5f, -0.5f,  1.0f, 0.0f,
         0.5f,  0.5f,  1.0f, 1.0f,

        -0.5f, -0.5f,  0.0f, 0.0f,
         0.5f,  0.5f,  1.0f, 1.0f,
        -0.5f,  0.5f,  0.0f, 1.0f,
    };

    this->MAX_PARTICLES = maxParticles > 0 ? maxParticles : 0;

    glGenVertexArrays(1, &_quadVAO);
    glBindVertexArray(_quadVAO);
        // Static quad vbo
        glGenBuffers(1, &_quadVBO);
        glBindBuffer(GL_ARRAY_BUFFER, _quadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

        // Quad's local position vec2
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);

        // Quad's UV Coords vec2
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2*sizeof(float)));

        // DYNAMIC INSTANCE VBO
        glGenBuffers(1, &_instanceVBO);
        glBindBuffer(GL_ARRAY_BUFFER, _instanceVBO);
        // basically just reserving a large pool of memory in advance without any initial upload
        glBufferData(GL_ARRAY_BUFFER, MAX_PARTICLES * sizeof(ParticleInstanceData), nullptr, GL_STREAM_DRAW);
        constexpr uint32_t stride = sizeof(ParticleInstanceData);
        // Location 2:instance world position vec3
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(ParticleInstanceData, _position));
        glVertexAttribDivisor(2, 1); // Advance once per instance, NOT per vertex
        // Location 3: INstance Color vec4
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(ParticleInstanceData, _color));
        glVertexAttribDivisor(3, 1);
        // Location 4: Instance size float
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(ParticleInstanceData, _size));
        glVertexAttribDivisor(4, 1);
        // Location 5: Instance rotation angle float
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(ParticleInstanceData, _angle));
        glVertexAttribDivisor(5, 1);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

}

void opengl_particle_renderer::BeginParticleRendering(const Camera3D &cam){
    _particleShader->bindShader();
    _particleShader->setMat4("uProjection", cam.getProjectionMatrix());
    _particleShader->setMat4("uView", cam.getViewMatrix());
    _particleShader->setInt("uUseTexture", 0);

    glBindVertexArray(_quadVAO);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
}

void opengl_particle_renderer::DrawParticles(const std::vector<ParticleInstanceData> &instances, bool additive){
    if(instances.empty()) return;

    if(additive){
        // For stuff like fire, sparks, glow etc
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    }else{
        // Stuff like smoke and dust
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    glBindBuffer(GL_ARRAY_BUFFER, _instanceVBO);
    // This orphans the previous buffer andprevents the CPU from stallingwhile the gpu finishes reading last frame's data
    glBufferData(GL_ARRAY_BUFFER, sizeof(ParticleInstanceData) * MAX_PARTICLES, nullptr, GL_STREAM_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(ParticleInstanceData) * instances.size(), instances.data());
    // Done copying the active instances to the VRAM

    // Now the fiinal draw call
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(instances.size()));
}

void opengl_particle_renderer::EndParticleRendering(){
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_STENCIL_TEST);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

/*
Ay, amor (ay, amor)
Te fuiste sin decir adiós
Por favor (por favor)
Vuelve con mi corazón
Tu boca está pintada en las estrellas
Un color hermoso cantando "Doncella"
Así es, amor (así es, amor)
Es tan bonito y hecho pedazos
Ay, amor
No quiero verte al frente de otra en Ibiza, por favor
Bailando pasos en sus brazos, qué dolor
¿Qué pasa si más nunca me dejas en paz?
Llevo mil años amándote ya
No me puedo controlar
Yo te tengo que borrar
Fue tan bonito y hecho pedazos
Llámame, llámame, llámame ya
Llámame, llámame, llámame ya
Llámame, llámame, llámame ya
Llámame, llámame, llámame ya
Llámame, llámame, llámame ya
Llámame, llámame, llámame ya
Llámame, llámame, llámame ya
Llámame, llámame, llámame ya
Pero el amor te tiene que decir: "ay, no puedo"
*/
