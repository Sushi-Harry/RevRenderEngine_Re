#include "core/resource_manager.hpp"

#include <utility>
#include "ecs/model_loader.hpp"
#include "renderer/material.hpp"

void ResourceManager::Init(){

    std::vector<std::string> default_faces = {
        "revrender/assets/skybox/basicDay/right.jpg",
        "revrender/assets/skybox/basicDay/left.jpg",
        "revrender/assets/skybox/basicDay/top.jpg",
        "revrender/assets/skybox/basicDay/bottom.jpg",
        "revrender/assets/skybox/basicDay/back.jpg",
        "revrender/assets/skybox/basicDay/front.jpg"
    };

    auto default_shader = Shader::Create("default_shader", "revrender/assets/core/default_shader.vert", "revrender/assets/core/default_shader.frag");
    load_shader(default_shader->getName(), default_shader);

    // This is something new.
    // =====.        \     /
    //  |   |         \   /
    //  |   |          \ /
    // =====' EFAULT    =  ALUES
    // 0 = default_diffuse
    // 1 = default_roughness
    // 2 = default_metalness
    // 3 = default_normal
    _next_tex_id = 0;

    auto default_texture_diffuse = Texture2D::CreateDefault(REV_TEXTURE_TYPE::REV_DIFFUSE);
    _textures_2d[_next_tex_id] = default_texture_diffuse;
    _tex_path_to_id["default_diffuse"] = _next_tex_id++;

    auto default_texture_roughness = Texture2D::CreateDefault(REV_TEXTURE_TYPE::REV_ROUGHNESS);
    _textures_2d[_next_tex_id] = default_texture_roughness;
    _tex_path_to_id["default_roughness"] = _next_tex_id++;

    auto default_texture_metalness = Texture2D::CreateDefault(REV_TEXTURE_TYPE::REV_METALNESS);
    _textures_2d[_next_tex_id] = default_texture_metalness;
    _tex_path_to_id["default_metalness"] = _next_tex_id++;

    auto default_texture_normal = Texture2D::CreateDefault(REV_TEXTURE_TYPE::REV_NORMAL);
    _textures_2d[_next_tex_id] = default_texture_normal;
    _tex_path_to_id["default_normal"] = _next_tex_id++;

    Material default_material;
    default_material._diffuse_texture   = 0;
    default_material._roughness_texture = 1;
    default_material._metalness_texture = 2;
    default_material._normal_texture    = 3;
    default_material._roughness         = 0.5F;
    default_material._metalness         = 0.0F;
    default_material._has_roughness_map = false;
    default_material._has_metalness_map = false;
    load_material("default_material", default_material);

    // Default model loading
    Model default_model = {._meshes={}, ._path={}};
    load_model(default_model);

    // Skybox shader loaded with all the other default shaders
    load_shader("skybox", "revrender/assets/core/skybox.vert", "revrender/assets/core/skybox.frag");

    // Shadow Map Shader
    load_shader("shadow_map_shader", "revrender/assets/core/default_shadow_map.vert", "revrender/assets/core/default_shadow_map.frag");
    load_shader("point_shadow_map_shader", "revrender/assets/core/point_shadow_map.vert", "revrender/assets/core/point_shadow_map.frag");


    // Post Processing shaders preloading
    // Chromatic aberration shader
    load_shader("chromatic_aberration", "revrender/assets/core/postprocessing_shader/chromatic_aberration.vert", "revrender/assets/core/postprocessing_shader/chromatic_aberration.frag");
    // Pixelation Shader
    load_shader("pixelation", "revrender/assets/core/postprocessing_shader/pixelation.vert", "revrender/assets/core/postprocessing_shader/pixelation.frag");
    // CRT Shader
    load_shader("crt", "revrender/assets/core/postprocessing_shader/crt.vert", "revrender/assets/core/postprocessing_shader/crt.frag");
    // Film Grain shader
    load_shader("filmgrain", "revrender/assets/core/postprocessing_shader/filmgrain.vert", "revrender/assets/core/postprocessing_shader/filmgrain.frag");
    // Fxaa shader
    load_shader("fxaa", "revrender/assets/core/postprocessing_shader/fxaa.vert", "revrender/assets/core/postprocessing_shader/fxaa.frag");
    // ACES Tonemapping Shader
    load_shader("aces", "revrender/assets/core/postprocessing_shader/aces_tonemapping.vert", "revrender/assets/core/postprocessing_shader/aces_tonemapping.frag");
    // Bloom Shaders
    load_shader("bloom_downsample", "revrender/assets/core/postprocessing_shader/bloom.vert", "revrender/assets/core/postprocessing_shader/bloom_downsample.frag");
    load_shader("bloom_upsample", "revrender/assets/core/postprocessing_shader/bloom.vert", "revrender/assets/core/postprocessing_shader/bloom_upsample.frag");
    load_shader("bloom_composite", "revrender/assets/core/postprocessing_shader/bloom.vert", "revrender/assets/core/postprocessing_shader/bloom_composite.frag");
    // SSR
    load_shader("ssr", "revrender/assets/core/postprocessing_shader/ssr.vert", "revrender/assets/core/postprocessing_shader/ssr.frag");
    // Loading the shader for G-Buffer
    load_shader("geometry_buffer", "revrender/assets/core/default_gshader.vert", "revrender/assets/core/default_gshader.frag");
    // Loading the shader for deferred lighting
    load_shader("default_shader_deferred", "revrender/assets/core/default_lit_shader_deferred.vert", "revrender/assets/core/default_lit_shader_deferred.frag");
    load_shader("default_shader_deferred_cook_torrance", "revrender/assets/core/default_lit_cook_torrance_deferred.vert", "revrender/assets/core/default_lit_cook_torrance_deferred.frag");
    // Forward Lit Pass Shader
    load_shader("forward_pbr_probe", "revrender/assets/core/forward_lit_pass.vert", "revrender/assets/core/forward_lit_pass.frag");
    // Voxelization Pass Shader // this one also includes a geometry shader
    load_shader("voxelization_shader", "revrender/assets/core/voxelization.vert", "revrender/assets/core/voxelization.frag", "revrender/assets/core/voxelization.geom");
    load_shader("voxel_compact_shader", "revrender/assets/core/voxel_compact.comp");
    load_shader("voxel_debug_shader", "revrender/assets/core/voxel_debug.vert", "revrender/assets/core/voxel_debug.frag");
    load_shader("voxel_light_injection_shader", "revrender/assets/core/voxel_light_injection.comp");

    load_shader("build_indirect_shader", "revrender/assets/core/build_indirect.comp");
    // Loading the default shader for Particle System
    load_shader("default_particle", "revrender/assets/core/default_particle.vert", "revrender/assets/core/default_particle.frag");

    // Loading the default cubemap
    load_cubemap("skybox", std::make_shared<Cubemap>(default_faces));
}


// =========         ||
// ||                ||
// =========         ||
//        ||         ||
// ========= HADER   ======== LOADING
uint32_t ResourceManager::load_shader(const std::string& name, const std::shared_ptr<Shader>& shader){
    if(_shaders_name_to_id.contains(name)){
        return _shaders_name_to_id.at(name);
    }

    uint32_t id = _next_shader_id++;
    _shaders[id] = shader;
    _shaders_name_to_id[name] = id;
    return id;
}

uint32_t ResourceManager::load_shader(const std::string& name, const std::string& c_path){
    if(_shaders_name_to_id.contains(name)){
        return _shaders_name_to_id.at(name);
    }

    uint32_t id = _next_shader_id++;
    _shaders[id] = Shader::CreateComputeShader(name, c_path);
    _shaders_name_to_id[name] = id;
    return id;
}

uint32_t ResourceManager::load_shader(const std::string& name, const std::string& v_path, const std::string& f_path, const std::string& g_path){
    if(_shaders_name_to_id.contains(name)){
        return _shaders_name_to_id.at(name);
    }

    uint32_t id = _next_shader_id++;
    _shaders[id] = Shader::Create(name, v_path, f_path, g_path);
    _shaders_name_to_id[name] = id;
    return id;
}

std::shared_ptr<Shader> ResourceManager::get_shader(const std::string& name) const {
    if(_shaders_name_to_id.contains(name)){
        return _shaders.at(_shaders_name_to_id.at(name));
    }
    return _shaders.at(0);
}

std::shared_ptr<Shader> ResourceManager::get_shader(uint32_t id) const {
    if(_shaders.contains(id)){
        return _shaders.at(id);
    }
    return _shaders.at(0);
}


//=========      ||
//   ||          ||
//   ||          ||
//   ||          ||
//   || EXTURE   ======== OADING
uint32_t ResourceManager::load_texture(const std::string& path, REV_TEXTURE_TYPE type){
    if(_tex_path_to_id.contains(path)){
        return _tex_path_to_id[path];
    }

    uint32_t id = _next_tex_id++;
    _textures_2d[id] = Texture2D::Create(path);
    _tex_path_to_id[path] = id;

    return id;
}

std::shared_ptr<Texture2D> ResourceManager::get_texture(const std::string& path) const {
    if(_tex_path_to_id.contains(path)){
        // This is definitely one of the most unnecessarily complex ways to write this.
        // return _textures_2d.find(_tex_path_to_id.find(path)->second)->second; // Commenting this line cause there's a better way
        return _textures_2d.at(_tex_path_to_id.at(path));
    }
    return _textures_2d.at(0);
}

uint32_t ResourceManager::load_texture(const std::shared_ptr<Texture2D>& tex){
    if(_tex_path_to_id.contains(tex->getPath())){
        return _tex_path_to_id.at(tex->getPath());
    }
    uint32_t id = _next_tex_id++;
    _textures_2d[id] = tex;
    _tex_path_to_id[tex->getPath()] = id;
    return id;
}

std::shared_ptr<Texture2D> ResourceManager::get_texture(uint32_t id) const {
    if(_textures_2d.contains(id)){
        return _textures_2d.at(id);
    }
    return _textures_2d.at(0);
}


// |\    /|          ||
// |\\  //|          ||
// ||\\//||          ||
// ||    ||          ||
// ||    || ATERIAL  ======== OADING
uint32_t ResourceManager::load_material(const std::string& name, const Material& mat){
    if(_materials_name_to_id.contains(name)){
        return _materials_name_to_id.at(name);
    }
    uint32_t id = _next_mat_id++;
    _materials[id] = mat;
    _materials_name_to_id[name] = id;
    return id;
}

uint32_t ResourceManager::load_material(const std::string& name, uint32_t diffuse, uint32_t roughness, uint32_t metalness, std::shared_ptr<Shader> shader, bool has_roughness_map, bool has_metalness_map){
    if (_materials_name_to_id.contains(name)) {
        return _materials_name_to_id.at(name);
    }
    uint32_t id = _next_mat_id++;

    Material new_mat;
    new_mat._diffuse_texture   = diffuse;
    new_mat._roughness_texture = roughness;
    new_mat._metalness_texture = metalness;
    new_mat._normal_texture    = 3; // DEFAULT NORMAL TEXTURE AT [texture id = 3]
    new_mat._has_roughness_map = has_roughness_map;
    new_mat._has_metalness_map = has_metalness_map;
    new_mat._shader            = shader;

    _materials[id] = new_mat;
    _materials_name_to_id[name] = id;

    return id;
}

const Material& ResourceManager::get_material(uint32_t id) const {
    if(_materials.contains(id)){
        return _materials.at(id);
    }
    return _materials.at(0);
}

Material& ResourceManager::get_material_mutable(uint32_t id) {
    if (_materials.contains(id)) {
        return _materials.at(id);
    }
    return _materials.at(0);
}


// |\    /|       ||
// |\\  //|       ||
// ||\\//||       ||
// || \/ ||       ||
// ||    || ODEL  ======== OADING
uint32_t ResourceManager::load_model(const Model& model){
    if(_models_path_to_id.contains(model._path)){
        return _models_path_to_id.at(model._path);
    }
    uint32_t id = _next_model_id++;
    _models[id] = model;
    _models_path_to_id[model._path] = id;
    return _models_path_to_id.at(model._path);
}

uint32_t ResourceManager::load_model(const std::string& path){
    if(_models_path_to_id.contains(path)){
        return _models_path_to_id.at(path);
    }
    uint32_t id = _next_model_id++;
    _models[id] = ModelLoader::load_to_gpu(path, *this);
    _models_path_to_id[path] = id;
    return id;
}

const Model& ResourceManager::get_model(const std::string& path) const{
    if(_models_path_to_id.contains(path)){
        return _models.at(_models_path_to_id.at(path));
    }
    return _models.at(0);
}

const Model& ResourceManager::get_model(uint32_t id) const {
    if(_models.contains(id)){
        return _models.at(id);
    }
    return _models.at(0);
}

// =========         ||
// ||                ||
// ||                ||
// ||                ||
// ========= UBEMAP  ======== OADING
uint32_t ResourceManager::load_cubemap(const std::string& name, std::shared_ptr<Cubemap> cube_map){
    if(_cubemaps_name_to_id.contains(name)){
        return _cubemaps_name_to_id.at(name);
    }
    uint32_t id = _next_cmap_id++;
    _cubemaps[id] = std::move(cube_map);
    _cubemaps_name_to_id[name] = id;
    return id;
}

uint32_t ResourceManager::load_cubemap(const std::string& name, const std::vector<std::string>& faces_path){
    if(_cubemaps_name_to_id.contains(name)){
        return _cubemaps_name_to_id.at(name);
    }
    uint32_t id = _next_cmap_id++;
    _cubemaps[id] = std::make_shared<Cubemap>(faces_path);
    _cubemaps_name_to_id[name] = id;
    return id;
}

std::shared_ptr<Cubemap> ResourceManager::get_cubemap(const std::string& name){
    if(_cubemaps_name_to_id.contains(name)){
        return _cubemaps.at(_cubemaps_name_to_id.at(name));
    }
    return _cubemaps.at(0);
}

std::shared_ptr<Cubemap> ResourceManager::get_cubemap(uint32_t id){
    if(_cubemaps.contains(id)){
        return _cubemaps.at(id);
    }
    return _cubemaps.at(0);
}
