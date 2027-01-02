#pragma once

#include "core/resource_manager.hpp"
#include "renderer/framebuffer.hpp"
#include <string>
#include <cstdint>
#include <iostream>

struct yyjson_mut_doc;
struct yyjson_mut_val;
struct yyjson_val;

class PostProcessingEffect;

struct PostProcessingContext{
    glm::vec2 _resolution;
    float _time;

    glm::mat4 _view;
    glm::mat4 _projection;

    uint32_t _g_albedo_spec = 0;
    uint32_t _g_normal = 0;
    uint32_t _g_position = 0;
};

class PostProcessingSystem{
public:
    void Init(uint32_t width, uint32_t height);
    void Resize(uint32_t width, uint32_t height);

    template <typename T, typename...Args>
    void AddEffect(Args&&... args){
        _effects.push_back(std::make_unique<T>(std::forward<Args>(args)...));
    }
    uint32_t Execute(uint32_t initial_src_texture, ResourceManager& res_mgr, const PostProcessingContext& ctx);

    const std::vector<std::unique_ptr<PostProcessingEffect>>& getEffects() const { return _effects; }
private:
    std::shared_ptr<Framebuffer> _ping_pong_fbos[2];
    std::vector<std::unique_ptr<PostProcessingEffect>> _effects;
};

class PostProcessingEffect{
public:
    PostProcessingEffect(const std::string& name) : _name(name), _is_enabled(false) {}
    virtual ~PostProcessingEffect() = default;

    virtual void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) = 0;

    virtual void onRenderGUI() = 0;

    // For writing settings to default.json
    virtual void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const {}
    virtual void Deserialize(yyjson_val* obj) {}

    const std::string& getName() const { return _name; }
    bool isEnabled() const { return _is_enabled; }
    void Enable() { _is_enabled = true; }
    void Disable() { _is_enabled = false; }

protected:
    std::string _name;
    bool _is_enabled;
};

class ChromaticAbberation : public PostProcessingEffect{
public:
    ChromaticAbberation() : PostProcessingEffect("chromatic_aberration"), _intensity(0.005F) {}

    void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) override;
    void onRenderGUI() override;

    void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const override;
    void Deserialize(yyjson_val* obj) override;

private:
    float _intensity = 0.0F;

};

class Pixelation : public PostProcessingEffect{
public:
    Pixelation() : PostProcessingEffect("pixelation"), _block_size(8.0F) {}

    void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) override;
    void onRenderGUI() override;

    void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const override;
    void Deserialize(yyjson_val* obj) override;

private:
    float _block_size = 8.0F;
};


class CRT : public PostProcessingEffect{
public:
    CRT() : PostProcessingEffect("crt"), _intensity(0.2F), _line_count(1000.0F) {}
    void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) override;
    void onRenderGUI() override;

    void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const override;
    void Deserialize(yyjson_val* obj) override;

private:
    float _line_count;
    float _intensity;
};


class FilmGrain : public PostProcessingEffect{
public:
    FilmGrain() : PostProcessingEffect("filmgrain"), _intensity(0.5F) {}
    void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) override;
    void onRenderGUI() override;

    void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const override;
    void Deserialize(yyjson_val* obj) override;
private:
    float _intensity;

};


class FXAA : public PostProcessingEffect{
public:
    FXAA() : PostProcessingEffect("fxaa") {}
    void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) override;
    void onRenderGUI() override;

    void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const override;
    void Deserialize(yyjson_val* obj) override;

};

class ACESTonemapping : public PostProcessingEffect {
public:
    ACESTonemapping() : PostProcessingEffect("aces"), _exposure(1.0F) {}
    void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) override;
    void onRenderGUI() override;

    void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const override;
    void Deserialize(yyjson_val* obj) override;
private:
    float _exposure = 1.0F;
};


class Bloom : public PostProcessingEffect{
public:
    Bloom() : PostProcessingEffect("bloom") {}

    void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) override;
    void onRenderGUI() override;
    void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const override;
    void Deserialize(yyjson_val* obj) override;

private:
    void EnsureMipChain(uint32_t width, uint32_t height);

    static constexpr int MIP_COUNT = 5;
    std::shared_ptr<Framebuffer> _mip_fbos[MIP_COUNT];
    glm::ivec2 _mip_sizes[MIP_COUNT]{};
    uint32_t _last_width = 0;
    uint32_t _last_height = 0;

    float _threshold = 1.0F;
    float _soft_knee = 0.5F;
    float _filter_radius = 0.005F;
    float _strength = 0.04F;
};

class SSR : public PostProcessingEffect {
public:
    SSR() : PostProcessingEffect("ssr") {}

    void Render(ResourceManager& res_mgr, uint32_t source_texture_id, std::shared_ptr<Framebuffer> dest_fbo, const PostProcessingContext& ctx) override;
    void onRenderGUI() override;
    void Serialize(yyjson_mut_doc* doc, yyjson_mut_val* obj) const override;
    void Deserialize(yyjson_val* obj) override;

private:
    int _max_steps = 40;
    int _binary_steps = 6;
    float _step_size = 0.15F;
    float _thickness = 0.35F;
    float _max_roughness = 0.65F;
    float _strength = 1.0F;
};
