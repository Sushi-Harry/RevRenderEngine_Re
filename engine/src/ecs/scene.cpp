#include "ecs/scene.hpp"
#include "ecs/entity.hpp"
#include "ecs/components.hpp"


Scene::Scene() = default;
Scene::~Scene() {}


Entity Scene::create_entity(const std::string& name){
    Entity entity(_registry.create(), this);

    entity.addComponent<TransformComponent>();
    auto& tag = entity.addComponent<TagComponent>();
    tag._tag = name;

    return entity;
}

Entity Scene::create_spot_light(const std::string& name, glm::vec3 color){
    // Only adding the transform component and the point light component to an empty entity to create an entity that works as a point light
    Entity entity(_registry.create(), this);
    entity.addComponent<TransformComponent>();

    auto& light = entity.addComponent<SpotLightComponent>();
    light._color = color;

    auto& tag = entity.addComponent<TagComponent>();
    tag._tag = name;

    return entity;
}

Entity Scene::create_directional_light(const std::string& name, glm::vec3 color){
    Entity entity(_registry.create(), this);
    entity.addComponent<TransformComponent>();

    auto& light = entity.addComponent<DirectionalLightComponent>();
    light._color = color;

    auto& tag = entity.addComponent<TagComponent>();
    tag._tag = name;

    return entity;
}

Entity Scene::create_point_light(const std::string &name, glm::vec3 color){
    Entity entity(_registry.create(), this);
    entity.addComponent<TransformComponent>();
    auto& light = entity.addComponent<PointLightComponent>();
    light._color = color;

    auto& tag = entity.addComponent<TagComponent>();
    tag._tag = name;

    return entity;
}

Entity Scene::create_particle_system(const ParticleSystemDesc& desc) {
    Entity entity = create_entity(desc.name); // Adds TagComponent + TransformComponent
    entity.getComponent<TransformComponent>().setPosition(desc.position);

    entity.addComponent<ParticleSystem>(
        desc.props,
        desc.position,
        desc.shader_id,
        desc.additive,
        desc.max_particles
    );

    return entity;
}

Entity Scene::create_3d_model(ResourceManager& res_mgr, const std::string& name, const std::string& path, const std::string& shader, const std::string& v_path, const std::string& f_path){
    Entity entity(_registry.create(), this);
    entity.addComponent<TransformComponent>();

    uint32_t model_id = res_mgr.load_model(path);
    uint32_t shader_id = res_mgr.load_shader(shader, v_path, f_path);
    auto& model = entity.addComponent<MeshComponent>(MeshComponent{._model_id=model_id, ._shader_id=shader_id});

    auto& tag = entity.addComponent<TagComponent>();
    tag._tag = name;

    return entity;
}

void Scene::onUpdate(float deltaTime, const Camera3D& cam, RenderSystem& render_sys, ResourceManager& res_mgr){
    render_sys.BeginFrame(cam);

    auto mesh_view = _registry.view<TransformComponent, MeshComponent>();
    for(auto entity : mesh_view){
        auto [transform, mesh_comp] = mesh_view.get<TransformComponent, MeshComponent>(entity);
        const Model& model = res_mgr.get_model(mesh_comp._model_id);
        glm::mat4 entity_transform = transform.getTransform();

        for(const auto& mesh : model._meshes){
            RenderCall packet;
            packet._shader_id = mesh_comp._shader_id;
            packet._material_id = model._material_ids[mesh._material_idx];
            packet._vao         = mesh._vert_array;
            packet._idx_count   = mesh._vert_array->getElementBuffer()->getCount();
            packet._model_matrix = entity_transform * mesh._local_transform;
            packet._world_aabb = mesh._local_aabb.Transform(packet._model_matrix);
            packet._entity_id = entity;
            render_sys.Submit(packet, res_mgr);
        }
    }

    auto particle_view = _registry.view<TransformComponent, ParticleSystem>();
    for (auto entity : particle_view) {
        auto& transform = particle_view.get<TransformComponent>(entity);
        auto& ps = particle_view.get<ParticleSystem>(entity);
        ps.Update(deltaTime, cam.getViewPos(), transform.GetPosition());
    }
}

void Scene::update_active_slights(const std::vector<SpotLightComponent>& updated_data){
    auto view = _registry.view<SpotLightComponent>();
    unsigned int i = 0;
    for(auto entity : view){
        if(i >= updated_data.size()){
            break;
        }
        auto& light = view.get<SpotLightComponent>(entity);
        light = updated_data[i];
        i++;
    }
}

std::vector<SpotLightComponent> Scene::get_active_spot_lights() const {
    std::vector<SpotLightComponent> lights;
    auto view = _registry.view<SpotLightComponent>();
    for(auto entity : view) {
        lights.push_back(view.get<SpotLightComponent>(entity));
    }
    return lights;
}

std::vector<PointLightComponent> Scene::get_active_point_lights() const {
    std::vector<PointLightComponent> lights;
    auto view = _registry.view<PointLightComponent>();
    for(auto entity : view) {
        lights.push_back(view.get<PointLightComponent>(entity));
    }
    return lights;
}

DirectionalLightComponent Scene::get_directional_light() const {
    if(!_registry.storage<DirectionalLightComponent>()->empty()){
        auto entity = _registry.view<DirectionalLightComponent>().front();
        return _registry.view<DirectionalLightComponent>().get<DirectionalLightComponent>(entity);
    }
    // Return an inactive fallback if no entity contains a light component
    DirectionalLightComponent inactive_light;
    inactive_light._enabled = false;
    return inactive_light;
}

std::vector<ParticleSystem*> Scene::get_active_particle_systems(){
    std::vector<ParticleSystem*> active_systems;
    auto view = _registry.view<ParticleSystem>();
    for (auto entity : view) {
        auto& ps = view.get<ParticleSystem>(entity);
        active_systems.push_back(&ps);
    }
    return active_systems;
}

// Coast to coast, LA to Chicago, western male
// Across the north and south, to Key Largo, love for sale
// ========        =========
// ||              ||     ||
// ========        ||     ||
//       ||        ||     ||
// ======== MOOTH  ========= PERATOR
