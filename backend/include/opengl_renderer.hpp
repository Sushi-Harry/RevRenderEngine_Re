#pragma once
#include "renderer/api.hpp"
#include "glad/glad.h"

class opengl_renderer : public RenderingAPI{
public:
    opengl_renderer() = default;
    void Init() override;
    void setViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) override;
    void clearColor(const glm::vec4& color) override;
    void clear() override;
    void clear_fb_color_attachment(uint32_t attachment_idx, uint32_t clear_value) override;
    void clear_depth_buffer_bit_only() override;
    void toggle_cursor_input_mode(CursorInputMode mode) override;

    void clearImage3D(uint32_t texture_id) override;
    void bindImageTexture(uint32_t unit, uint32_t texture_id, int access) override;
    void beginVoxelizationPass(uint32_t resolution) override;
    void endVoxelizationPass(uint32_t window_width, uint32_t window_height) override;
    uint32_t createTexture3D(uint32_t resolution) override;
    void copyImage3D(uint32_t src_tex, uint32_t dst_tex, uint32_t resolution) override;
    void generateMipmaps3D(uint32_t tex_id) override;
    void dispatchCompute(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) override;

    void drawElements(const std::shared_ptr<VertexArray>& vert_array, uint32_t idx_cnt = 0) override;
    void drawLines(const std::shared_ptr<VertexArray>& vert_array, uint32_t vert_cnt) override;

    void setDepthTest(bool enabled) override;
    void blitDepthBuffer(uint32_t src_fbo_id, uint32_t dst_fbo_id, uint32_t width, uint32_t height) override;

    void setLineWidth(float width) override;

    void bindTexture(uint32_t _id, uint32_t slot) override;
    void deleteTexture3D(uint32_t id) override;

    void dispatchComputeIndirect(size_t offset) override;

    void draw_full_screen_quad() override;

    float get_time() override;

private:
    std::shared_ptr<VertexArray> _vao;
};
