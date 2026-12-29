#include "core/scene_serializer.hpp"

#include "ecs/entity.hpp"
#include "yyjson.h"
#include "ecs/scene.hpp"
#include "ecs/components.hpp"
#include "core/resource_manager.hpp"
#include "renderer/render_system.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>


namespace {
    yyjson_mut_val* WriteVec3(yyjson_mut_doc* doc, const glm::vec3& v){
        yyjson_mut_val* arr = yyjson_mut_arr(doc);
        yyjson_mut_arr_add_real(doc, arr, v.x);
        yyjson_mut_arr_add_real(doc, arr, v.y);
        yyjson_mut_arr_add_real(doc, arr, v.z);
        return arr;
    }

    yyjson_mut_val* WriteVec4(yyjson_mut_doc* doc, const glm::vec4& v){
        yyjson_mut_val* arr = yyjson_mut_arr(doc);
        yyjson_mut_arr_add_real(doc, arr, v.x);
        yyjson_mut_arr_add_real(doc, arr, v.y);
        yyjson_mut_arr_add_real(doc, arr, v.z);
        yyjson_mut_arr_add_real(doc, arr, v.w);
        return arr;
    }

    glm::vec3 ReadVec3(yyjson_val* arr, const glm::vec3& fallback = glm::vec3(0.0F)) {
        if (!arr || !yyjson_is_arr(arr) || yyjson_arr_size(arr) < 3) return fallback;
        return glm::vec3(
            static_cast<float>(yyjson_get_num(yyjson_arr_get(arr, 0))),
            static_cast<float>(yyjson_get_num(yyjson_arr_get(arr, 1))),
            static_cast<float>(yyjson_get_num(yyjson_arr_get(arr, 2)))
        );
    }

    glm::vec4 ReadVec4(yyjson_val* arr, const glm::vec4& fallback = glm::vec4(1.0F)) {
        if (!arr || !yyjson_is_arr(arr) || yyjson_arr_size(arr) < 4) return fallback;
        return glm::vec4(
            static_cast<float>(yyjson_get_num(yyjson_arr_get(arr, 0))),
            static_cast<float>(yyjson_get_num(yyjson_arr_get(arr, 1))),
            static_cast<float>(yyjson_get_num(yyjson_arr_get(arr, 2))),
            static_cast<float>(yyjson_get_num(yyjson_arr_get(arr, 3)))
        );
    }

    float ReadFloat(yyjson_val* obj, const char* key, float fallback = 0.0F){
        yyjson_val* v = yyjson_obj_get(obj, key);
        return (v && yyjson_is_num(v)) ? static_cast<float>(yyjson_get_num(v)) : fallback;
    }

    int ReadInt(yyjson_val* obj, const char* key, int fallback = 0) {
        yyjson_val* v = yyjson_obj_get(obj, key);
        return (v && yyjson_is_num(v)) ? static_cast<int>(yyjson_get_int(v)) : fallback;
    }

    bool ReadBool(yyjson_val* obj, const char* key, bool fallback = false) {
        yyjson_val* v = yyjson_obj_get(obj, key);
        return (v && yyjson_is_bool(v)) ? yyjson_get_bool(v) : fallback;
    }

    const char* ReadStr(yyjson_val* obj, const char* key, const char* fallback = "") {
        yyjson_val* v = yyjson_obj_get(obj, key);
        return (v && yyjson_is_str(v)) ? yyjson_get_str(v) : fallback;
    }
}

bool SceneSerializer::Save(const std::string &filepath, Scene &scene, const ResourceManager &res_mgr, const VXGISettings& vxgiConfig, const Skybox* skybox, const PostProcessingSystem* pp_sys){
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);

    yyjson_mut_val* vxgi = yyjson_mut_obj(doc);
    yyjson_mut_obj_add_int(doc, vxgi, "resolution", vxgiConfig._resolution);
    yyjson_mut_obj_add_real(doc, vxgi, "intensity", vxgiConfig._GIIntensity);
    yyjson_mut_obj_add_val(doc, vxgi, "gridMin", WriteVec3(doc, vxgiConfig._gridMin));
    yyjson_mut_obj_add_val(doc, vxgi, "gridMax", WriteVec3(doc, vxgiConfig._gridMax));
    yyjson_mut_obj_add_val(doc, root, "vxgi", vxgi);

    if (skybox && !skybox->_name.empty()) {
        yyjson_mut_obj_add_str(doc, root, "skybox", skybox->_name.c_str());
    }

    yyjson_mut_val* entitiesArr = yyjson_mut_arr(doc);
    auto& reg = scene.get_registry();
    auto view = reg.view<TagComponent>();

    for(auto entityID : view){
        Entity ent{entityID, &scene};
        yyjson_mut_val* eObj = yyjson_mut_obj(doc);

        // tag Component
        const auto& tag = ent.getComponent<TagComponent>();
        yyjson_mut_obj_add_str(doc, eObj, "tag", tag._tag.c_str());

        // transform component
        if (ent.hasComponent<TransformComponent>()) {
            auto& tr = ent.getComponent<TransformComponent>();
            yyjson_mut_val* tObj = yyjson_mut_obj(doc);
            yyjson_mut_obj_add_val(doc, tObj, "position", WriteVec3(doc, tr.GetPosition()));
            yyjson_mut_obj_add_val(doc, tObj, "rotation", WriteVec3(doc, tr.GetRotation()));
            yyjson_mut_obj_add_val(doc, tObj, "scale", WriteVec3(doc, tr.GetScale()));
            yyjson_mut_obj_add_val(doc, eObj, "transform", tObj);
        }

        // Mesh
        if (ent.hasComponent<MeshComponent>()) {
            const auto& meshComp = ent.getComponent<MeshComponent>();
            const Model& mdl = res_mgr.get_model(meshComp._model_id);
            if (!mdl._path.empty()) {
                yyjson_mut_val* mObj = yyjson_mut_obj(doc);
                yyjson_mut_obj_add_str(doc, mObj, "path", mdl._path.c_str());

                yyjson_mut_val* matsArr = yyjson_mut_arr(doc);
                for (uint32_t matId : mdl._material_ids) {
                    const auto& mat = res_mgr.get_material(matId);
                    yyjson_mut_val* matObj = yyjson_mut_obj(doc);

                    yyjson_mut_obj_add_val(doc, matObj, "baseColor", WriteVec3(doc, mat._base_color));
                    yyjson_mut_obj_add_real(doc, matObj, "roughness", mat._roughness);
                    yyjson_mut_obj_add_real(doc, matObj, "metalness", mat._metalness);
                    yyjson_mut_obj_add_bool(doc, matObj, "hasDiffuseMap", mat._has_diffuse_map);
                    yyjson_mut_obj_add_bool(doc, matObj, "hasRoughnessMap", mat._has_roughness_map);
                    yyjson_mut_obj_add_bool(doc, matObj, "hasMetalnessMap", mat._has_metalness_map);

                    yyjson_mut_arr_append(matsArr, matObj);
                }
                yyjson_mut_obj_add_val(doc, mObj, "materials", matsArr);

                yyjson_mut_obj_add_val(doc, eObj, "mesh", mObj);
            }
        }

        // Directional Light
        if (ent.hasComponent<DirectionalLightComponent>()) {
            const auto& dl = ent.getComponent<DirectionalLightComponent>();
            yyjson_mut_val* dObj = yyjson_mut_obj(doc);
            yyjson_mut_obj_add_bool(doc, dObj, "enabled", dl._enabled);
            yyjson_mut_obj_add_val(doc, dObj, "direction", WriteVec3(doc, dl._direction));
            yyjson_mut_obj_add_val(doc, dObj, "color", WriteVec3(doc, dl._color));
            yyjson_mut_obj_add_real(doc, dObj, "ambient", dl._ambient);
            yyjson_mut_obj_add_real(doc, dObj, "diffuse", dl._diffuse);
            yyjson_mut_obj_add_val(doc, eObj, "directionalLight", dObj);
        }

        // Spot Light
        if (ent.hasComponent<SpotLightComponent>()) {
            const auto& sl = ent.getComponent<SpotLightComponent>();
            yyjson_mut_val* sObj = yyjson_mut_obj(doc);
            yyjson_mut_obj_add_bool(doc, sObj, "enabled", sl._enabled);
            yyjson_mut_obj_add_val(doc, sObj, "color", WriteVec3(doc, sl._color));
            yyjson_mut_obj_add_val(doc, sObj, "direction", WriteVec3(doc, sl._direction));
            yyjson_mut_obj_add_real(doc, sObj, "ambient", sl._ambient);
            yyjson_mut_obj_add_real(doc, sObj, "diffuse", sl._diffuse);
            yyjson_mut_obj_add_real(doc, sObj, "specular", sl._specular);
            yyjson_mut_obj_add_real(doc, sObj, "constant", sl._constant);
            yyjson_mut_obj_add_real(doc, sObj, "linear", sl._linear);
            yyjson_mut_obj_add_real(doc, sObj, "quadratic", sl._quadratic);
            yyjson_mut_obj_add_real(doc, sObj, "innerCutoff", sl._inner_cutoff);
            yyjson_mut_obj_add_real(doc, sObj, "outerCutoff", sl._outer_cutoff);
            yyjson_mut_obj_add_val(doc, eObj, "spotLight", sObj);
        }

        // Point Light
        if (ent.hasComponent<PointLightComponent>()) {
            const auto& pl = ent.getComponent<PointLightComponent>();
            yyjson_mut_val* pObj = yyjson_mut_obj(doc);
            yyjson_mut_obj_add_bool(doc, pObj, "enabled", pl._enabled != 0u);
            yyjson_mut_obj_add_val(doc, pObj, "color", WriteVec3(doc, pl._color));
            yyjson_mut_obj_add_real(doc, pObj, "ambient", pl._ambient);
            yyjson_mut_obj_add_real(doc, pObj, "diffuse", pl._diffuse);
            yyjson_mut_obj_add_real(doc, pObj, "specular", pl._specular);
            yyjson_mut_obj_add_real(doc, pObj, "constant", pl._constant);
            yyjson_mut_obj_add_real(doc, pObj, "linear", pl._linear);
            yyjson_mut_obj_add_real(doc, pObj, "quadratic", pl._quadratic);
            yyjson_mut_obj_add_real(doc, pObj, "farPlane", pl._far_plane);
            yyjson_mut_obj_add_val(doc, eObj, "pointLight", pObj);
        }

        // Particle System
        if (ent.hasComponent<ParticleSystem>()) {
            auto& ps = ent.getComponent<ParticleSystem>();
            const auto& props = ps.GetEmitterProperties();
            yyjson_mut_val* psObj = yyjson_mut_obj(doc);
            yyjson_mut_obj_add_bool(doc, psObj, "additive", ps.IsAdditive());
            yyjson_mut_obj_add_real(doc, psObj, "spawnRate", props._spawnRate);
            yyjson_mut_obj_add_real(doc, psObj, "lifetime", props._lifetime);
            yyjson_mut_obj_add_real(doc, psObj, "gravity", props._gravity);
            yyjson_mut_obj_add_val(doc, psObj, "startColor", WriteVec4(doc, props._startColor));
            yyjson_mut_obj_add_val(doc, psObj, "endColor", WriteVec4(doc, props._endColor));
            yyjson_mut_obj_add_val(doc, eObj, "particleSystem", psObj);
        }

        yyjson_mut_arr_append(entitiesArr, eObj);
    }

    yyjson_mut_obj_add_val(doc, root, "entities", entitiesArr);

    // Post Processing Shit
    if (pp_sys) {
        yyjson_mut_val* ppObj = yyjson_mut_obj(doc);
        for (const auto& effect : pp_sys->getEffects()) {
            yyjson_mut_val* eObj = yyjson_mut_obj(doc);
            yyjson_mut_obj_add_bool(doc, eObj, "enabled", effect->isEnabled());
            effect->Serialize(doc, eObj);
            yyjson_mut_obj_add_val(doc, ppObj, effect->getName().c_str(), eObj);
        }
        yyjson_mut_obj_add_val(doc, root, "postProcessing", ppObj);
    }

    // Ensure parent directory exists
    std::filesystem::path p(filepath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path());
    }

    yyjson_write_flag flags = YYJSON_WRITE_PRETTY;
    yyjson_write_err err;
    bool ok = yyjson_mut_write_file(filepath.c_str(), doc, flags, nullptr, &err);
    if (!ok) {
        std::cerr << "[SceneSerializer] Save failed: " << err.msg << "\n";
    }

    yyjson_mut_doc_free(doc);
    return ok;
}

bool SceneSerializer::Load(const std::string &filepath, Scene &scene, ResourceManager &res_mgr, RenderSystem &renderSystem, Skybox* skybox, PostProcessingSystem* pp_sys){
    yyjson_read_err err;
    yyjson_doc* doc = yyjson_read_file(filepath.c_str(), 0, nullptr, &err);
    if (!doc) {
        std::cerr << "[SceneSerializer] Load failed (" << filepath << "): " << err.msg << "\n";
        return false;
    }

    yyjson_val* root = yyjson_doc_get_root(doc);
    if (!root || !yyjson_is_obj(root)) {
        yyjson_doc_free(doc);
        return false;
    }

    // Clear existing scene
    scene.get_registry().clear();

    // 1. VXGI Settings
    if (yyjson_val* vxgi = yyjson_obj_get(root, "vxgi")) {
        auto& cfg = renderSystem._voxelConfig;
        int res = ReadInt(vxgi, "resolution", cfg._resolution);
        if (res != cfg._resolution) {
            renderSystem.resizeVoxelGrid(res);
        }
        cfg._GIIntensity = ReadFloat(vxgi, "intensity", cfg._GIIntensity);
        cfg._gridMin = ReadVec3(yyjson_obj_get(vxgi, "gridMin"), cfg._gridMin);
        cfg._gridMax = ReadVec3(yyjson_obj_get(vxgi, "gridMax"), cfg._gridMax);
        // cfg._dirty = true;
    }

    // Skybox
    if (skybox) {
        std::string skyboxName = ReadStr(root, "skybox");
        if (!skyboxName.empty()) {
            std::filesystem::path folder = std::filesystem::path("revrender/assets/skybox") / skyboxName;
            auto faces = ResolveSkyboxFaces(folder); // put ResolveSkyboxFaces in a shared header or anonymous namespace
            if (faces.size() == 6) {
                skybox->setCubemap(res_mgr, skyboxName, faces);
            }
        }
    }

    // 2. Entities
    yyjson_val* entitiesArr = yyjson_obj_get(root, "entities");
    if (entitiesArr && yyjson_is_arr(entitiesArr)) {
        size_t idx, max;
        yyjson_val* eObj;
        yyjson_arr_foreach(entitiesArr, idx, max, eObj) {
            std::string tag = ReadStr(eObj, "tag", "Entity");
            Entity ent = scene.create_entity(tag);

            // Transform
            if (yyjson_val* tObj = yyjson_obj_get(eObj, "transform")) {
                auto& tr = ent.getComponent<TransformComponent>();
                tr.setPosition(ReadVec3(yyjson_obj_get(tObj, "position")));
                tr.setRotation(ReadVec3(yyjson_obj_get(tObj, "rotation")));
                tr.setScale(ReadVec3(yyjson_obj_get(tObj, "scale"), glm::vec3(1.0f)));
            }

            // Mesh
            if (yyjson_val* mObj = yyjson_obj_get(eObj, "mesh")) {
                std::string path = ReadStr(mObj, "path");
                if (!path.empty()) {
                    uint32_t modelId = res_mgr.load_model(path);
                    ent.addComponent<MeshComponent>(MeshComponent{._model_id = modelId});

                    yyjson_val* matsArr = yyjson_obj_get(mObj, "materials");
                    if (matsArr && yyjson_is_arr(matsArr)) {
                        auto& mdl = res_mgr.get_model(modelId);
                        size_t idx, max;
                        yyjson_val* matObj;
                        yyjson_arr_foreach(matsArr, idx, max, matObj) {
                            if (idx >= mdl._material_ids.size()) break;

                            auto& mat = res_mgr.get_material_mutable(mdl._material_ids[idx]);
                            mat._base_color = ReadVec3(yyjson_obj_get(matObj, "baseColor"), mat._base_color);
                            mat._roughness = ReadFloat(matObj, "roughness", mat._roughness);
                            mat._metalness = ReadFloat(matObj, "metalness", mat._metalness);
                            mat._has_diffuse_map = ReadBool(matObj, "hasDiffuseMap", mat._has_diffuse_map);
                            mat._has_roughness_map = ReadBool(matObj, "hasRoughnessMap", mat._has_roughness_map);
                            mat._has_metalness_map = ReadBool(matObj, "hasMetalnessMap", mat._has_metalness_map);
                        }
                    }
                }
            }

            // Directional Light
            if (yyjson_val* dObj = yyjson_obj_get(eObj, "directionalLight")) {
                DirectionalLightComponent dl{};
                dl._enabled = ReadBool(dObj, "enabled", true);
                dl._direction = ReadVec3(yyjson_obj_get(dObj, "direction"), glm::vec3(0.0f, -1.0f, -1.0f));
                dl._color = ReadVec3(yyjson_obj_get(dObj, "color"), glm::vec3(1.0f));
                dl._ambient = ReadFloat(dObj, "ambient", 0.1f);
                dl._diffuse = ReadFloat(dObj, "diffuse", 1.0f);
                ent.addComponent<DirectionalLightComponent>(dl);
            }

            // Spot Light
            if (yyjson_val* sObj = yyjson_obj_get(eObj, "spotLight")) {
                SpotLightComponent sl{};
                sl._enabled = ReadBool(sObj, "enabled", true);
                sl._color = ReadVec3(yyjson_obj_get(sObj, "color"), glm::vec3(1.0f));
                sl._direction = ReadVec3(yyjson_obj_get(sObj, "direction"), glm::vec3(0.0f, -1.0f, 0.0f));
                sl._ambient = ReadFloat(sObj, "ambient", 0.1f);
                sl._diffuse = ReadFloat(sObj, "diffuse", 1.0f);
                sl._specular = ReadFloat(sObj, "specular", 1.0f);
                sl._constant = ReadFloat(sObj, "constant", 1.0f);
                sl._linear = ReadFloat(sObj, "linear", 0.09f);
                sl._quadratic = ReadFloat(sObj, "quadratic", 0.032f);
                sl._inner_cutoff = ReadFloat(sObj, "innerCutoff", 12.5f);
                sl._outer_cutoff = ReadFloat(sObj, "outerCutoff", 17.5f);
                ent.addComponent<SpotLightComponent>(sl);
            }

            // Point Light
            if (yyjson_val* pObj = yyjson_obj_get(eObj, "pointLight")) {
                PointLightComponent pl{};
                pl._enabled = ReadBool(pObj, "enabled", true) ? 1u : 0u;
                pl._color = ReadVec3(yyjson_obj_get(pObj, "color"), glm::vec3(1.0f));
                pl._ambient = ReadFloat(pObj, "ambient", 0.1f);
                pl._diffuse = ReadFloat(pObj, "diffuse", 1.0f);
                pl._specular = ReadFloat(pObj, "specular", 1.0f);
                pl._constant = ReadFloat(pObj, "constant", 1.0f);
                pl._linear = ReadFloat(pObj, "linear", 0.09f);
                pl._quadratic = ReadFloat(pObj, "quadratic", 0.032f);
                pl._far_plane = ReadFloat(pObj, "farPlane", 25.0f);
                ent.addComponent<PointLightComponent>(pl);
            }

            // Particle System
            if (yyjson_val* psObj = yyjson_obj_get(eObj, "particleSystem")) {
                EmitterProperties props{};
                props._spawnRate = ReadFloat(psObj, "spawnRate", 25.0f);
                props._lifetime = ReadFloat(psObj, "lifetime", 2.0f);
                props._gravity = ReadFloat(psObj, "gravity", 2.0f);
                props._startColor = ReadVec4(yyjson_obj_get(psObj, "startColor"), glm::vec4(1.0f));
                props._endColor = ReadVec4(yyjson_obj_get(psObj, "endColor"), glm::vec4(0.0f));

                uint32_t shaderId = res_mgr.load_shader("default_particle", "revrender/assets/core/default_particle.vert", "revrender/assets/core/default_particle.frag");

                ParticleSystemDesc desc{
                    .name = tag,
                    .position = ent.getComponent<TransformComponent>().GetPosition(),
                    .props = props,
                    .shader_id = shaderId,
                    .additive = ReadBool(psObj, "additive", false),
                    .max_particles = 1000
                };
                scene.get_registry().destroy(ent.getEntityID());
                scene.create_particle_system(desc);
            }
        }
        renderSystem._voxelConfig._dirty = true;
        for (auto& c : renderSystem._point_shadow_cache) c._dirty = true;
    }

    // Last. Post Processing Shit
    if (pp_sys) {
        if (yyjson_val* ppObj = yyjson_obj_get(root, "postProcessing")) {
            for (const auto& effect : pp_sys->getEffects()) {
                if (yyjson_val* eObj = yyjson_obj_get(ppObj, effect->getName().c_str())) {
                    if (ReadBool(eObj, "enabled", false)) effect->Enable();
                    else effect->Disable();
                    effect->Deserialize(eObj);
                }
            }
        }
    }

    yyjson_doc_free(doc);
    return true;
}
