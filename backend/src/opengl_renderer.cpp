#include "opengl_renderer.hpp"
#include "core/application.hpp"
#include <GLFW/glfw3.h>

#define CHECK_GL(msg) { \
    GLenum err; \
    while ((err = glGetError()) != GL_NO_ERROR) \
        std::cout << "[GL ERROR] " << msg << " -> 0x" << std::hex << err << std::dec << "\n"; \
}

std::unique_ptr<RenderingAPI> RenderingAPI::create(){
    return std::make_unique<opengl_renderer>();
}

void opengl_renderer::Init(){
    float quadVertices[] = {
        -1.0f,  1.0f, 0.0f,   0.0f, 1.0f,
        -1.0f, -1.0f, 0.0f,   0.0f, 0.0f,
        1.0f, -1.0f, 0.0f,   1.0f, 0.0f,
        1.0f,  1.0f, 0.0f,   1.0f, 1.0f
    };

    uint32_t indices[] = {
        0, 1, 2,
        2, 3, 0
    };

    _vao = VertexArray::Create();
    BufferLayout layout ={
        {"aPosition", ShaderDataType::FLOAT3},
        {"aTexCoords", ShaderDataType::FLOAT2}
    };
    auto _vbo = VertexBuffer::Create(quadVertices, sizeof(quadVertices), BufferUsageType::STATIC);
    _vbo->setLayout(layout);
    _vao->addVertexBuffer(_vbo);
    auto _ebo = ElementBuffer::Create(indices, 6, BufferUsageType::STATIC);
    _vao->setElementBuffer(_ebo);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_STENCIL_TEST);
}

void opengl_renderer::clearColor(const glm::vec4& color){
    glClearColor(color.r, color.g, color.b, color.a);
}

void opengl_renderer::clear(){
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void opengl_renderer::clear_fb_color_attachment(uint32_t attachment_idx, uint32_t clear_value){
    int clearVal = clear_value;
    glClearBufferiv(GL_COLOR, attachment_idx, &clearVal);
}

void opengl_renderer::clear_depth_buffer_bit_only(){
    glClear(GL_DEPTH_BUFFER_BIT);
}

void opengl_renderer::setViewport(uint32_t x, uint32_t y, uint32_t w, uint32_t h){
    glViewport(x, y, w, h);
}

void opengl_renderer::setLineWidth(float w){
    glLineWidth(w);
}

void opengl_renderer::drawElements(const std::shared_ptr<VertexArray>& vert_array, uint32_t idx_cnt){
    vert_array->bind();
    uint32_t cnt = idx_cnt ? idx_cnt : vert_array->getElementBuffer()->getCount();
    glDrawElements(GL_TRIANGLES, cnt, GL_UNSIGNED_INT, nullptr);
}

void opengl_renderer::drawLines(const std::shared_ptr<VertexArray>& vert_array, uint32_t vert_cnt){
    vert_array->bind();
    glDrawArrays(GL_LINES, 0, vert_cnt);
}

void opengl_renderer::bindTexture(uint32_t _id, uint32_t slot){
    glBindTextureUnit(slot, _id);
}

void opengl_renderer::toggle_cursor_input_mode(CursorInputMode mode){
    switch (mode) {

    case REV_CURSOR_DISABLED:{
        auto *window = static_cast<GLFWwindow*>(Application::getInstance().getWindow().getGLWindow());
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        break;
    }
    case REV_CURSOR_NORMAL:
        auto *window = static_cast<GLFWwindow*>(Application::getInstance().getWindow().getGLWindow());
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        break;
    }
}

void opengl_renderer::draw_full_screen_quad() {
    _vao->bind();
    glDrawElements(GL_TRIANGLES, _vao->getElementBuffer()->getCount(), GL_UNSIGNED_INT, nullptr);
}

float opengl_renderer::get_time(){
    return (float)glfwGetTime();
}

void opengl_renderer::clearImage3D(uint32_t texture_id){
    GLenum prior;
    while ((prior = glGetError()) != GL_NO_ERROR) {
        std::cout << "[GL PRIOR] before clearImage3D -> 0x" << std::hex << prior << std::dec << "\n";
    }

    glClearTexImage(texture_id, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    CHECK_GL("glClearTexImage itself");
}

void opengl_renderer::bindImageTexture(uint32_t unit, uint32_t texture_id, int access){
    glBindImageTexture(unit, texture_id, 0, GL_TRUE, 0, access, GL_RGBA8);
}

void opengl_renderer::beginVoxelizationPass(uint32_t resolution){
    glViewport(0, 0, resolution, resolution);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
}

void opengl_renderer::endVoxelizationPass(uint32_t window_width, uint32_t window_height){
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glViewport(0, 0, window_width, window_height);
}

void opengl_renderer::dispatchCompute(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) {
    glDispatchCompute(groups_x, groups_y, groups_z);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
}

uint32_t opengl_renderer::createTexture3D(uint32_t resolution){
    uint32_t texID = 0;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_3D, texID);

    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    int mipLevels = 1 + static_cast<int>(std::floor(std::log2(static_cast<double>(resolution))));
    glTexStorage3D(GL_TEXTURE_3D, mipLevels, GL_RGBA8, resolution, resolution, resolution);

    glBindTexture(GL_TEXTURE_3D, 0);
    return texID;
}

void opengl_renderer::copyImage3D(uint32_t src_tex, uint32_t dst_tex, uint32_t resolution) {
    // Flush any prior error so we only see copyImageSubData's error
    while (glGetError() != GL_NO_ERROR) {}

    glCopyImageSubData(
        src_tex, GL_TEXTURE_3D, 0, 0, 0, 0,
        dst_tex, GL_TEXTURE_3D, 0, 0, 0, 0,
        resolution, resolution, resolution
    );

    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        std::cout << "[GL ERROR] glCopyImageSubData itself -> 0x"
                  << std::hex << err << std::dec << "\n";
    }
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_UPDATE_BARRIER_BIT);
}

void opengl_renderer::setDepthTest(bool enabled) {
    if (enabled) glEnable(GL_DEPTH_TEST);
    else         glDisable(GL_DEPTH_TEST);
}

void opengl_renderer::blitDepthBuffer(uint32_t src_fbo_id, uint32_t dst_fbo_id, uint32_t width, uint32_t height) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, src_fbo_id);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dst_fbo_id);
    glBlitFramebuffer(
        0, 0, width, height,
        0, 0, width, height,
        GL_DEPTH_BUFFER_BIT, GL_NEAREST
    );
    // Keep dst bound as the active draw framebuffer (or leave as-is if already bound)
    glBindFramebuffer(GL_FRAMEBUFFER, dst_fbo_id);
}

void opengl_renderer::generateMipmaps3D(uint32_t tex_id){
    glBindTexture(GL_TEXTURE_3D, tex_id);
    glGenerateMipmap(GL_TEXTURE_3D);
    glBindTexture(GL_TEXTURE_3D, 0);

    glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
}

void opengl_renderer::deleteTexture3D(uint32_t id){
    glDeleteTextures(1, &id);
}

void opengl_renderer::dispatchComputeIndirect(size_t offset){
    glDispatchComputeIndirect(static_cast<GLintptr>(offset));
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
}
