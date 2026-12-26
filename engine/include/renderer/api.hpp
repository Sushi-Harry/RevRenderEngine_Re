#pragma once

#include <cstdint>
#include "core/utilities.hpp"
#include "glm/glm.hpp"
#include "renderer/vertex_array.hpp"

class RenderingAPI{
public:
    virtual ~RenderingAPI() = default;

    virtual void Init() = 0;
    virtual void setViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) = 0;
    virtual void clearColor(const glm::vec4& color) = 0;
    virtual void clear() = 0;
    virtual void clear_fb_color_attachment(uint32_t attachment_idx, uint32_t clear_value) = 0;
    virtual void clear_depth_buffer_bit_only() = 0;
    virtual void toggle_cursor_input_mode(CursorInputMode mode) = 0;

    virtual void clearImage3D(uint32_t texture_id) = 0;
    virtual void bindImageTexture(uint32_t unit, uint32_t texture_id, int access) = 0;
    virtual void beginVoxelizationPass(uint32_t resolution) = 0;
    virtual void endVoxelizationPass(uint32_t window_width, uint32_t window_height) = 0;
    virtual uint32_t createTexture3D(uint32_t resolution) = 0;
    virtual void copyImage3D(uint32_t src_tex, uint32_t dst_tex, uint32_t resolution) = 0;

    virtual void dispatchCompute(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z) = 0;

    virtual void drawElements(const std::shared_ptr<VertexArray>& vert_array, uint32_t idx_cnt = 0) = 0;
    virtual void drawLines(const std::shared_ptr<VertexArray>& vert_array, uint32_t vert_cnt) = 0;

    virtual void setDepthTest(bool enabled) = 0;
    virtual void blitDepthBuffer(uint32_t src_fbo_id, uint32_t dst_fbo_id, uint32_t width, uint32_t height) = 0;
    virtual void dispatchComputeIndirect(size_t offset) = 0;

    virtual void generateMipmaps3D(uint32_t tex_id) = 0;

    virtual void setLineWidth(float width) = 0;

    virtual void bindTexture(uint32_t _id, uint32_t slot) = 0;
    virtual void deleteTexture3D(uint32_t id) = 0;

    virtual void draw_full_screen_quad() = 0;

    virtual float get_time() = 0;

    static std::unique_ptr<RenderingAPI> create();
};
