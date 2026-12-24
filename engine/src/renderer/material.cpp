#include "renderer/material.hpp"

#include "core/resource_manager.hpp"
#include "core/utilities.hpp"

void Material::Apply(ResourceManager& res_mgr, std::shared_ptr<Shader> _shader) const {
    // Scalar fallbacks + map flags
    _shader->setFloat("u_Material._roughness", _roughness);
    _shader->setFloat("u_Material._metalness", _metalness);
    _shader->setInt("u_Material._has_roughness_map", _has_roughness_map ? 1 : 0);
    _shader->setInt("u_Material._has_metalness_map", _has_metalness_map ? 1 : 0);
    _shader->setInt("u_Material._has_diffuse_map", _has_diffuse_map ? 1 : 0);

    // Diffuse (always bound)
    if(_has_diffuse_map){
        auto texDiff = res_mgr.get_texture(_diffuse_texture);
        texDiff->bind(TextureSlots::REV_MATERIAL_DIFFUSE);
        _shader->setInt("u_Material._texture_diffuse", TextureSlots::REV_MATERIAL_DIFFUSE);
    }else{
        _shader->setVec3("u_Material._base_color", _base_color);
    }
    // Roughness
    if (_has_roughness_map) {
        auto texRough = res_mgr.get_texture(_roughness_texture);
        texRough->bind(TextureSlots::REV_MATERIAL_ROUGHNESS);
        _shader->setInt("u_Material._texture_roughness", TextureSlots::REV_MATERIAL_ROUGHNESS);
    }
    // Metalness
    if (_has_metalness_map) {
        auto texMetal = res_mgr.get_texture(_metalness_texture);
        texMetal->bind(TextureSlots::REV_MATERIAL_METALNESS);
        _shader->setInt("u_Material._texture_metalness", TextureSlots::REV_MATERIAL_METALNESS);
    }
}
