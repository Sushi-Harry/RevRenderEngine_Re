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


// BLOOM
void Bloom::EnsureMipChain(uint32_t width, uint32_t height){
    if(_last_height == height && _last_width == width && _mip_fbos[0]) return;
    _last_width = width;
    _last_height = height;

    uint32_t w = width, h = height;
    for(int i = 0; i < MIP_COUNT; i++){
        w = std::max(1u, w/2);
        h = std::max(1u, h/2);

        _mip_sizes[i] = { static_cast<int>(w), static_cast<int>(h) };

        if(!_mip_fbos[i]){
            FramebufferSpecs specs{};
            specs._width = w;
            specs._height = h;
            specs._attachments = { FramebufferTextureFormat::REV_FB_RGBA16F };
            _mip_fbos[i] = Framebuffer::Create(specs);
        }else{
            _mip_fbos[i]->resize(w, h);
        }
    }
}

void Bloom::Render(ResourceManager &res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext &ctx){
    uint32_t baseW = static_cast<uint32_t>(ctx._resolution.x);
    uint32_t baseH = static_cast<uint32_t>(ctx._resolution.y);

    if(baseW == 0 || baseH == 0) return;

    EnsureMipChain(baseW, baseH);

    // Downsample Chain
    auto down = res_mgr.get_shader("bloom_downsample");
    down->bindShader();
    down->setInt("u_SceneTexture", 0);
    down->setFloat("u_Threshold", _threshold);
    down->setFloat("u_SoftKnee", _soft_knee);

    uint32_t currentTex = source_texture_id;
    glm::vec2 currentSize = ctx._resolution;

    for(int i = 0; i < MIP_COUNT; i++){
        _mip_fbos[i]->bind();
            glViewport(0, 0, _mip_sizes[i].x, _mip_sizes[i].y);
            down->setVec2("u_SrcTexelSize", 1.0F / currentSize);
            down->setInt("u_MipLevel", i);
            glBindTextureUnit(0, currentTex);
            GeneralRenderCalls::draw_full_screen_quad();
        _mip_fbos[i]->unbind();

        currentTex = _mip_fbos[i]->get_color_attachment_id();
        currentSize = glm::vec2(_mip_sizes[i]);
    }

    // Upsample chain
    auto upShader = res_mgr.get_shader("bloom_upsample");
    upShader->bindShader();
    upShader->setInt("u_SceneTexture", 0);
    upShader->setFloat("u_FilterRadius", _filter_radius);

    // With additive blending
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glBlendEquation(GL_FUNC_ADD);

    for (int i = MIP_COUNT - 1; i > 0; --i) {
        _mip_fbos[i - 1]->bind();
        glViewport(0, 0, _mip_sizes[i - 1].x, _mip_sizes[i - 1].y);
        glBindTextureUnit(0, _mip_fbos[i]->get_color_attachment_id());
        GeneralRenderCalls::draw_full_screen_quad();
        _mip_fbos[i - 1]->unbind();
    }

    glDisable(GL_BLEND);

    // Composite into the destination framebuffer
    dest_fbo->bind();
        glViewport(0, 0, baseW, baseH);
        auto compShader = res_mgr.get_shader("bloom_composite");
        compShader->bindShader();
        compShader->setFloat("u_Strength", _strength);
        glBindTextureUnit(0, source_texture_id);
        compShader->setInt("u_SceneTexture", 0);
        glBindTextureUnit(1, _mip_fbos[0]->get_color_attachment_id());
        compShader->setInt("u_BloomTexture", 1);
        GeneralRenderCalls::draw_full_screen_quad();
    dest_fbo->unbind();
}

void Bloom::onRenderGUI(){
    ImGui::Checkbox("Bloom", &_is_enabled);
    if (_is_enabled) {
        ImGui::SliderFloat("Threshold", &_threshold, 0.0F, 5.0F, "%.2f");
        ImGui::SliderFloat("Soft Knee", &_soft_knee, 0.0F, 1.0F, "%.2f");
        ImGui::SliderFloat("Filter Radius", &_filter_radius, 0.001F, 0.02F, "%.4f");
        ImGui::SliderFloat("Strength", &_strength, 0.0F, 0.5F, "%.3f");
    }
}

void Bloom::Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const {
    yyjson_mut_obj_add_real(doc, obj, "threshold", _threshold);
    yyjson_mut_obj_add_real(doc, obj, "softKnee", _soft_knee);
    yyjson_mut_obj_add_real(doc, obj, "filterRadius", _filter_radius);
    yyjson_mut_obj_add_real(doc, obj, "strength", _strength);
}

void Bloom::Deserialize(yyjson_val* obj) {
    if (auto* v = yyjson_obj_get(obj, "threshold"); v && yyjson_is_num(v))
        _threshold = static_cast<float>(yyjson_get_num(v));
    if (auto* v = yyjson_obj_get(obj, "softKnee"); v && yyjson_is_num(v))
        _soft_knee = static_cast<float>(yyjson_get_num(v));
    if (auto* v = yyjson_obj_get(obj, "filterRadius"); v && yyjson_is_num(v))
        _filter_radius = static_cast<float>(yyjson_get_num(v));
    if (auto* v = yyjson_obj_get(obj, "strength"); v && yyjson_is_num(v))
        _strength = static_cast<float>(yyjson_get_num(v));
}

void SSR::Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) {
    dest_fbo->bind();
        auto shader = res_mgr.get_shader("ssr");
        shader->bindShader();
        shader->setMat4("u_View", ctx._view);
        shader->setMat4("u_Projection", ctx._projection);
        shader->setInt("u_MaxSteps", _max_steps);
        shader->setInt("u_BinarySteps", _binary_steps);
        shader->setFloat("u_StepSize", _step_size);
        shader->setFloat("u_Thickness", _thickness);
        shader->setFloat("u_MaxRoughness", _max_roughness);
        shader->setFloat("u_Strength", _strength);

        glBindTextureUnit(0, source_texture_id);
        shader->setInt("u_SceneTexture", 0);
        glBindTextureUnit(1, ctx._g_albedo_spec);
        shader->setInt("gAlbedoSpec", 1);
        glBindTextureUnit(2, ctx._g_normal);
        shader->setInt("gNormal", 2);
        glBindTextureUnit(3, ctx._g_position);
        shader->setInt("gPosition", 3);

        GeneralRenderCalls::draw_full_screen_quad();
    dest_fbo->unbind();
}

void SSR::onRenderGUI() {
    ImGui::Checkbox("Enabled", &_is_enabled);
    if (_is_enabled) {
        ImGui::SliderInt("Max Steps", &_max_steps, 8, 128);
        ImGui::SliderInt("Binary Steps", &_binary_steps, 0, 12);
        ImGui::SliderFloat("Step Size", &_step_size, 0.02F, 1.0F, "%.2f");
        ImGui::SliderFloat("Thickness", &_thickness, 0.05F, 2.0F, "%.2f");
        ImGui::SliderFloat("Max Roughness", &_max_roughness, 0.05F, 1.0F, "%.2f");
        ImGui::SliderFloat("Strength", &_strength, 0.0F, 1.0F, "%.2f");
    }
}

void SSR::Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const {
    yyjson_mut_obj_add_int(doc, obj, "maxSteps", _max_steps);
    yyjson_mut_obj_add_int(doc, obj, "binarySteps", _binary_steps);
    yyjson_mut_obj_add_real(doc, obj, "stepSize", _step_size);
    yyjson_mut_obj_add_real(doc, obj, "thickness", _thickness);
    yyjson_mut_obj_add_real(doc, obj, "maxRoughness", _max_roughness);
    yyjson_mut_obj_add_real(doc, obj, "strength", _strength);
}

void SSR::Deserialize(yyjson_val* obj) {
    if (auto* v = yyjson_obj_get(obj, "maxSteps"); v && yyjson_is_num(v))
        _max_steps = static_cast<int>(yyjson_get_int(v));
    if (auto* v = yyjson_obj_get(obj, "binarySteps"); v && yyjson_is_num(v))
        _binary_steps = static_cast<int>(yyjson_get_int(v));
    if (auto* v = yyjson_obj_get(obj, "stepSize"); v && yyjson_is_num(v))
        _step_size = static_cast<float>(yyjson_get_num(v));
    if (auto* v = yyjson_obj_get(obj, "thickness"); v && yyjson_is_num(v))
        _thickness = static_cast<float>(yyjson_get_num(v));
    if (auto* v = yyjson_obj_get(obj, "maxRoughness"); v && yyjson_is_num(v))
        _max_roughness = static_cast<float>(yyjson_get_num(v));
    if (auto* v = yyjson_obj_get(obj, "strength"); v && yyjson_is_num(v))
        _strength = static_cast<float>(yyjson_get_num(v));
}
