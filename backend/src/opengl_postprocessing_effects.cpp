#include "imgui.h"
#include "renderer/postprocessing.hpp"
#include "glad/glad.h"
#include "renderer/render_calls.hpp"
#include <yyjson.h>

void PostProcessingSystem::Init(uint32_t width, uint32_t height){
    FramebufferSpecs specs = {};
    specs._attachments = { FramebufferTextureFormat::REV_FB_RGBA8 };
    specs._width = width;
    specs._height = height;
    _ping_pong_fbos[0] = Framebuffer::Create(specs);
    _ping_pong_fbos[1] = Framebuffer::Create(specs);
}

void PostProcessingSystem::Resize(uint32_t width, uint32_t height){
    _ping_pong_fbos[0]->resize(width, height);
    _ping_pong_fbos[1]->resize(width, height);
}

uint32_t PostProcessingSystem::Execute(uint32_t initial_src_texture, ResourceManager& res_mgr, const PostProcessingContext& ctx){
    uint32_t currentSrc = initial_src_texture;
    bool horizontal = true;
    for(const auto& effect : _effects){
        if(!effect->isEnabled()){
            continue;
        }

        effect->Render(res_mgr, currentSrc, _ping_pong_fbos[horizontal], ctx);

        currentSrc = _ping_pong_fbos[horizontal]->get_color_attachment_id();
        horizontal = !horizontal;
    }
    return currentSrc;
}

void ChromaticAbberation::onRenderGUI(){
    ImGui::Checkbox("Enabled", &_is_enabled);
    if(_is_enabled){
        ImGui::SliderFloat("Intensity", &_intensity, 0.0F, 0.05F, "%.4F");
    }
}

void ChromaticAbberation::Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx){
    dest_fbo->bind();
        auto shader = res_mgr.get_shader("chromatic_aberration");
        shader->bindShader();
        shader->setFloat("u_Intensity", _intensity);
        glBindTextureUnit(0, source_texture_id);
        shader->setInt("u_SceneTexture", 0);
        GeneralRenderCalls::draw_full_screen_quad();
    dest_fbo->unbind();
}

void Pixelation::onRenderGUI(){
    ImGui::Checkbox("Enabled", &_is_enabled);
    if(_is_enabled){
        ImGui::SliderFloat("Block Size", &_block_size, 1.0F, 16.0F, "%.1f");
    }
}

void Pixelation::Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx){
    dest_fbo->bind();
        auto shader = res_mgr.get_shader("pixelation");
        shader->bindShader();
        shader->setFloat("u_BlockSize", _block_size);
        shader->setVec2("u_Resolution", ctx._resolution);
        glBindTextureUnit(0, source_texture_id);
        shader->setInt("u_SceneTexture", 0);
        GeneralRenderCalls::draw_full_screen_quad();
    dest_fbo->unbind();
}


void CRT::onRenderGUI(){
    ImGui::Checkbox("Enabled", &_is_enabled);
    if(_is_enabled){
        ImGui::SliderFloat("Line Count", &_line_count, 100.0F, 2000.0F, "%.0f");
        ImGui::SliderFloat("Intensity", &_intensity, 0.0F, 1.0F, "%.1f");
    }
}

void CRT::Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx){
    dest_fbo->bind();
        auto shader = res_mgr.get_shader("crt");
        shader->bindShader();
        shader->setFloat("u_Intensity", _intensity);
        shader->setFloat("u_LineCount", _line_count);
        glBindTextureUnit(0, source_texture_id);
        shader->setInt("u_SceneTexture", 0);
        GeneralRenderCalls::draw_full_screen_quad();
    dest_fbo->unbind();
}

void FilmGrain::onRenderGUI(){
    ImGui::Checkbox("Enabled", &_is_enabled);
    if(_is_enabled){
        ImGui::SliderFloat("Intensity", &_intensity, 0.0F, 1.0F, "%.1f");
    }
}

void FilmGrain::Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx){
    dest_fbo->bind();
        auto shader = res_mgr.get_shader("filmgrain");
        shader->bindShader();
        shader->setFloat("u_Intensity", _intensity);
        shader->setFloat("u_Time", ctx._time);
        glBindTextureUnit(0, source_texture_id);
        shader->setInt("u_SceneTexture", 0);
        GeneralRenderCalls::draw_full_screen_quad();
    dest_fbo->unbind();
}

void FXAA::onRenderGUI(){
    ImGui::Checkbox("Enabled", &_is_enabled);
}

void FXAA::Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx){
    dest_fbo->bind();
        auto shader = res_mgr.get_shader("fxaa");
        shader->bindShader();
        shader->setVec2("u_Resolution", ctx._resolution);
        glBindTextureUnit(0, source_texture_id);
        shader->setInt("u_SceneTexture", 0);
        GeneralRenderCalls::draw_full_screen_quad();
    dest_fbo->unbind();
}

void ACESTonemapping::onRenderGUI(){
    ImGui::Checkbox("Enabled", &_is_enabled);
    if (_is_enabled) {
        ImGui::SliderFloat("Exposure", &_exposure, 0.1F, 5.0F, "%.2f");
    }
}

void ACESTonemapping::Render(ResourceManager &res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext &ctx){
    dest_fbo->bind();
        auto shader = res_mgr.get_shader("aces");
        shader->bindShader();
        shader->setFloat("u_Exposure", _exposure);
        glBindTextureUnit(0, source_texture_id);
        shader->setInt("u_SceneTexture", 0);
        GeneralRenderCalls::draw_full_screen_quad();
    dest_fbo->unbind();
}


// Function overrides for saving settings into the default.json
void ACESTonemapping::Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const {
    yyjson_mut_obj_add_real(doc, obj, "exposure", _exposure);
}
void ACESTonemapping::Deserialize(yyjson_val* obj) {
    if (auto* v = yyjson_obj_get(obj, "exposure"); v && yyjson_is_num(v))
        _exposure = static_cast<float>(yyjson_get_num(v));
}

void ChromaticAbberation::Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const {
    yyjson_mut_obj_add_real(doc, obj, "intensity", _intensity);
}
void ChromaticAbberation::Deserialize(yyjson_val* obj) {
    if (auto* v = yyjson_obj_get(obj, "intensity"); v && yyjson_is_num(v))
        _intensity = static_cast<float>(yyjson_get_num(v));
}

void Pixelation::Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const {
    yyjson_mut_obj_add_real(doc, obj, "blockSize", _block_size);
}
void Pixelation::Deserialize(yyjson_val* obj) {
    if (auto* v = yyjson_obj_get(obj, "blockSize"); v && yyjson_is_num(v))
        _block_size = static_cast<float>(yyjson_get_num(v));
}

void CRT::Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const {
    yyjson_mut_obj_add_real(doc, obj, "lineCount", _line_count);
    yyjson_mut_obj_add_real(doc, obj, "intensity", _intensity);
}
void CRT::Deserialize(yyjson_val* obj) {
    if (auto* v = yyjson_obj_get(obj, "lineCount"); v && yyjson_is_num(v))
        _line_count = static_cast<float>(yyjson_get_num(v));
    if (auto* v = yyjson_obj_get(obj, "intensity"); v && yyjson_is_num(v))
        _intensity = static_cast<float>(yyjson_get_num(v));
}

void FilmGrain::Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const {
    yyjson_mut_obj_add_real(doc, obj, "intensity", _intensity);
}
void FilmGrain::Deserialize(yyjson_val* obj) {
    if (auto* v = yyjson_obj_get(obj, "intensity"); v && yyjson_is_num(v))
        _intensity = static_cast<float>(yyjson_get_num(v));
}

void FXAA::Serialize(yyjson_mut_doc *doc, yyjson_mut_val *obj) const{
    // yyjson_mut_obj_add_bool(doc, obj, "enabled", _is_enabled);
}

void FXAA::Deserialize(yyjson_val *obj){
    // if(auto* v = yyjson_obj_get(obj, "enabled"); v && yyjson_is_bool(v)){
    //     _is_enabled = static_cast<bool>(yyjson_get_bool(v));
    // }
}
