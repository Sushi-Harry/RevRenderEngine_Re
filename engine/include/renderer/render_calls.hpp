#pragma once

#include "entt/entity/fwd.hpp"
#include "renderer/api.hpp"
#include "renderer/culling.hpp"


class GeneralRenderCalls{
public:
    static void Init(){
        _render_api->Init();
    }
    static void setViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height){
        _render_api->setViewport(x, y, width, height);
    }
    static void clearColor(const glm::vec4& color){
        _render_api->clearColor(color);
    }
    static void clear(){
        _render_api->clear();
    }

    static void clear_fb_color_attchment(uint32_t attachment_idx, uint32_t clear_val){
        _render_api->clear_fb_color_attachment(attachment_idx, clear_val);
    }

    static void drawElements(const std::shared_ptr<VertexArray>& vert_array, uint32_t idx_cnt = 0){
        _render_api->drawElements(vert_array, idx_cnt);
    }
    static void drawLines(const std::shared_ptr<VertexArray>& vert_array, uint32_t vert_cnt){
        _render_api->drawLines(vert_array, vert_cnt);
    }

    static void setLineWidth(float width){
        _render_api->setLineWidth(width);
    }

    static void clear_depth_buffer_bit_only(){
        _render_api->clear_depth_buffer_bit_only();
    }

    static void toggle_cursor_input_mode(CursorInputMode mode){
        _render_api->toggle_cursor_input_mode(mode);
    }

    static void bindTexture(uint32_t _id, uint32_t slot){
        _render_api->bindTexture(_id, slot);
    }

    static uint32_t createTexture3D(uint32_t resolution){
        return _render_api->createTexture3D(resolution);
    }

    static void draw_full_screen_quad(){
        _render_api->draw_full_screen_quad();
    }

    static float get_time(){
        return _render_api->get_time();
    }

    static void clearImage3D(uint32_t texture_id){
        _render_api->clearImage3D(texture_id);
    }

    static void bindImageTexture(uint32_t unit, uint32_t texture_id, int access){
        _render_api->bindImageTexture(unit, texture_id, access);
    }

    static void beginVoxelizationPass(uint32_t resolution){
        _render_api->beginVoxelizationPass(resolution);
    }

    static void endVoxelizationPass(uint32_t window_width, uint32_t window_height){
        _render_api->endVoxelizationPass(window_width, window_height);
    }

    static void dispatchCompute(uint32_t groups_x, uint32_t groups_y, uint32_t groups_z){
        _render_api->dispatchCompute(groups_x, groups_y, groups_z);
    }

    static void copyImage3D(uint32_t src, uint32_t dst, uint32_t resolution){
        _render_api->copyImage3D(src, dst, resolution);
    }

    static void setDepthTest(bool enabled){
        _render_api->setDepthTest(enabled);
    }

    static void blitDepthBuffer(uint32_t src_fbo_id, uint32_t dst_fbo_id, uint32_t width, uint32_t height){
        _render_api->blitDepthBuffer(src_fbo_id, dst_fbo_id, width, height);
    }

    static void generateMipmaps3D(uint32_t tex_id){
        _render_api->generateMipmaps3D(tex_id);
    }

    static void deleteTexture3D(uint32_t id){
        _render_api->deleteTexture3D(id);
    }

    static void dispatchComputeIndirect(size_t offset){
        _render_api->dispatchComputeIndirect(offset);
    }

private:
    static std::unique_ptr<RenderingAPI> _render_api;
};


// A relatively lightweight struct to establish a base for a general draw call
struct RenderCall{
    uint32_t _shader_id;
    uint32_t _material_id;

    std::shared_ptr<VertexArray> _vao;
    uint32_t _idx_count;

    glm::mat4 _model_matrix;

    entt::entity _entity_id;

    bool _is_transparent = false;
    float _dist_to_cam = 0.0F;
    bool _is_dynamic = false;

    AABB _world_aabb;
};

class DrawCommands{
public:
    // Binds the VAO even if it's been previously bound
    static void DrawIndexed(const std::shared_ptr<VertexArray>& vao, uint32_t indexCount);
    // Assumes that the required vao is already bound
    static void DrawIndexed(uint32_t indexCount);
    // Static function to unbind any currently bound vao
    static void UnbindVAO();
};
