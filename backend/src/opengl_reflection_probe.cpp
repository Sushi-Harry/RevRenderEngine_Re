#include "renderer/reflection_probe.hpp"
#include "renderer/render_system.hpp"
#include "core/resource_manager.hpp"
#include "renderer/camera.hpp"

#include "glad/glad.h"
void ReflectionProbe::Init(){
    glGenFramebuffers(1, &_fbo);
    glGenRenderbuffers(1, &_depth_rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, _depth_rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, _resolution, _resolution);

    glGenTextures(1, &_cubemap_id);
    glBindTexture(GL_TEXTURE_CUBE_MAP, _cubemap_id);

    for(int i = 0; i < 6; i++){
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGBA16F, _resolution, _resolution, 0, GL_RGBA, GL_FLOAT, nullptr);
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    glBindFramebuffer(GL_FRAMEBUFFER, _fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, _depth_rbo);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ReflectionProbe::Capture(ResourceManager &res_mgr, RenderSystem &render_system, SceneData &scene_data, Skybox *skybox){
// basically gonna be drawing the scene from 6 perspectives in this method for the reflection probes.
// Here's the catch
/*
No g buffer
No post processing
No shadow maps
No Voxelization
No particle rendering and no debug passes
*/
// Let's go

    const glm::mat4 captureProj = glm::perspective(glm::radians(90.0F), 1.0F, 0.1F, 100.0F);
    const glm::mat4 captureViews[6] = {
        glm::lookAt(_position, _position + glm::vec3( 1.0F,  0.0F,  0.0F), glm::vec3(0.0F, -1.0F,  0.0F)), // +X
        glm::lookAt(_position, _position + glm::vec3(-1.0F,  0.0F,  0.0F), glm::vec3(0.0F, -1.0F,  0.0F)), // -X
        glm::lookAt(_position, _position + glm::vec3( 0.0F,  1.0F,  0.0F), glm::vec3(0.0F,  0.0F,  1.0F)), // +Y
        glm::lookAt(_position, _position + glm::vec3( 0.0F, -1.0F,  0.0F), glm::vec3(0.0F,  0.0F, -1.0F)), // -Y
        glm::lookAt(_position, _position + glm::vec3( 0.0F,  0.0F,  1.0F), glm::vec3(0.0F, -1.0F,  0.0F)), // +Z
        glm::lookAt(_position, _position + glm::vec3( 0.0F,  0.0F, -1.0F), glm::vec3(0.0F, -1.0F,  0.0F))  // -Z
    };
    GLint prevViewport[4];
    glGetIntegerv(GL_VIEWPORT, prevViewport);

    glViewport(0, 0, _resolution, _resolution);
    glBindFramebuffer(GL_FRAMEBUFFER, _fbo);

    // Camera's gonna be at the reflection probe's position so
    for(int i = 0; i < 6; i++){
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, _cubemap_id, 0);

        if (i == 0 && glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::cout << "[Probe] FBO INCOMPLETE: 0x" << std::hex << glCheckFramebufferStatus(GL_FRAMEBUFFER) << std::dec << "\n";
        }
        glClearColor(1.0F, 0.0F, 0.0F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        render_system.forwardLitPass(res_mgr, scene_data, captureViews[i], captureProj, _position);
        if (skybox) {
            Camera3D faceCam(_position);
            faceCam.setView(captureViews[i]);
            faceCam.setProjection(captureProj);
            skybox->draw(res_mgr, faceCam);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, _cubemap_id);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
    _dirty = false;
}
