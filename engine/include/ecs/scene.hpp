#pragma once

#include <string>
#include <cstdint>

#include "core/resource_manager.hpp"
#include "entt/entt.hpp"
#include "renderer/camera.hpp"
#include "renderer/render_system.hpp"
#include "renderer/skybox.hpp"

class Entity;

class Scene{
public:
    Scene();
    ~Scene();

    // Creates a kind of default entity that has just the transform component and the tag component.
    Entity create_entity(const std::string& name = "Empty Entity");
    // Creates a spot light type of entity
    Entity create_spot_light(const std::string& name = "Spot Light Object", glm::vec3 color = {1.0, 1.0, 1.0});
    // Creates a DIrectional Light type of entity
    Entity create_directional_light(const std::string& name = "Directional Light Object", glm::vec3 color = {1.0, 1.0, 1.0});
    // Creates a point light entity
    Entity create_point_light(const std::string& name = "Point Light Object", glm::vec3 color = { 1.0F, 1.0F, 1.0F});
    // Creates a Particle System Entity
    Entity create_particle_system(const ParticleSystemDesc& desc);
    //  ============================================
    //  || THIS PART IS STILL A WORK IN PROGRESS! ||
    //  ============================================
    // Entity create_camera(const std::string& name = "Camera Object");
    Entity create_3d_model(ResourceManager& res_mgr, const std::string& name, const std::string& path, const std::string& shader = "default_shader_deferred", const std::string& v_path = "revrender/assets/core/default_lit_shader_deferred.vert", const std::string& f_path = "revrender/assets/core/default_lit_shader_deferred.frag");

    const entt::registry& get_registry() const { return _registry; }
    entt::registry& get_registry() { return _registry; }

    void onUpdate(float deltaTime, const Camera3D& cam, RenderSystem& render_sys, ResourceManager& res_mgr);
    void update_active_slights(const std::vector<SpotLightComponent>& updated_data);

    std::vector<SpotLightComponent> get_active_spot_lights() const;
    DirectionalLightComponent get_directional_light() const;
    std::vector<PointLightComponent> get_active_point_lights() const;
    std::vector<ParticleSystem*> get_active_particle_systems();

private:
    entt::registry _registry;

    // Skybox Variables
    uint32_t _skybox_id = 0;

    friend class Entity;
};
