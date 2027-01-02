#include "core/sandbox_layer.hpp"
#include "ImGuizmo.h"
#include <filesystem>
#include "core/scene_serializer.hpp"
#include "events/event_dispatcher.hpp"
#include <chrono>
#include <unordered_set>
#include "core/application.hpp"
#include "imgui.h"
#include "imgui_internal.h"
#include "glad/glad.h"

#include "glm/gtc/type_ptr.hpp"

#define CHECK_GL(msg) { \
    GLenum err; \
    while ((err = glGetError()) != GL_NO_ERROR) \
        std::cout << "[GL ERROR] " << msg << " -> 0x" << std::hex << err << std::dec << "\n"; \
}

namespace fs = std::filesystem;
static bool drawFileBrowserSetup(
    const char* pop_up_name,
    std::string& current_dir,
    std::string& selected_path,
    const std::vector<std::string>& extensions = {}
){
    bool file_chosen = false;
    if(ImGui::BeginPopupModal(pop_up_name, nullptr, ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::Text("Dir: %s", current_dir.c_str());

        if (ImGui::Button(".. (Up)")) {
            fs::path parent = fs::path(current_dir).parent_path();
            if (!parent.empty()) {
                current_dir = parent.string();
            }
        }

        ImGui::Separator();

        ImGui::BeginChild("FileList", ImVec2(480, 260), true);
        if (fs::exists(current_dir) && fs::is_directory(current_dir)) {
            for (const auto& entry : fs::directory_iterator(current_dir)) {
                const auto& p = entry.path();
                std::string name = p.filename().string();

                if (entry.is_directory()) {
                    if (ImGui::Selectable(("[DIR] " + name).c_str(), false)) {
                        current_dir = p.string();
                    }
                } else {
                    std::string ext = p.extension().string();
                    bool match = extensions.empty();
                    for (const auto& allowed : extensions) {
                        if (ext == allowed) {
                            match = true;
                            break;
                        }
                    }
                    if (!match) continue;

                    if (ImGui::Selectable(name.c_str(), selected_path == p.string())) {
                        selected_path = p.string();
                    }
                }
            }
        }
        ImGui::EndChild();

        ImGui::Separator();
        ImGui::Text("Selected: %s", selected_path.empty() ? "(none)" : selected_path.c_str());

        if (ImGui::Button("Select", ImVec2(120, 0)) && !selected_path.empty()) {
            file_chosen = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    return file_chosen;
}

void SandboxLayer::onAttach(){
    _lastMouseX = 0.0F;
    _lastMouseY = 0.0F;
    _firstMouse = true;

    _resource_manager.Init();
    _render_system.Init();

    _scene_data._camera = Camera3D(glm::vec3(0.0F, 2.0F, 4.0F));
    _scene_data._camera.setProjection(glm::perspective(glm::radians(60.0F), (float)Application::getInstance().getWindow().getWidth() / (float)Application::getInstance().getWindow().getHeight(), 0.1F, 1000.0F));

    // Particle System
    EmitterProperties emitterProps = {
        ._spawnRate=3.0F,
        ._startColor=glm::vec4(1.0F),
        ._endColor=glm::vec4(0.0F),
        ._lifetime=100.0F,
        ._gravity=9.81F
    };

    _sbox = new Skybox(_resource_manager, "basicDay", {
        "revrender/assets/skybox/basicDay/right.jpg",
        "revrender/assets/skybox/basicDay/left.jpg",
        "revrender/assets/skybox/basicDay/top.jpg",
        "revrender/assets/skybox/basicDay/bottom.jpg",
        "revrender/assets/skybox/basicDay/back.jpg",
        "revrender/assets/skybox/basicDay/front.jpg"
    });


    // Post Processing System
    _postprocessing_system.Init(1280, 720);
    _postprocessing_system.AddEffect<SSR>();
    _postprocessing_system.AddEffect<Bloom>();
    _postprocessing_system.AddEffect<ACESTonemapping>();
    _postprocessing_system.AddEffect<FXAA>();
    _postprocessing_system.AddEffect<ChromaticAbberation>();
    _postprocessing_system.AddEffect<Pixelation>();
    _postprocessing_system.AddEffect<CRT>();
    _postprocessing_system.AddEffect<FilmGrain>();

    // TESTING ONLY
    _probe._position = glm::vec3(0.0F, 1.0F, 0.0F);
    _probe._boxMin   = glm::vec3(-15.0F, -6.0F, -15.0F);
    _probe._boxMax   = glm::vec3( 15.0F,  10.0F,  15.0F);
    _probe._resolution = 256;
    _probe.Init();


    uint32_t _particleShaderId = _resource_manager.load_shader("default_particle", "revrender/assets/core/default_particle.vert", "revrender/assets/core/default_particle.frag");
    if(!SceneSerializer::Load("revrender/assets/scenes/default.json", _scene, _resource_manager, _render_system, _sbox, &_postprocessing_system)){
        _scene.create_particle_system({.name="ParticleSystem1", .position=glm::vec3(0.0F), .props=emitterProps, .shader_id=_particleShaderId, .additive=false, .max_particles=1000});

        // Creating the cyborg
        _model_id = _resource_manager.load_model("revrender/assets/models/cyborg/cyborg.obj");
        Entity model_entity = _scene.create_entity("cyborg");
        auto& model = model_entity.addComponent<MeshComponent>(MeshComponent{._model_id=_model_id});
        // Creating the flat plane
        uint32_t _flat_plane_id = _resource_manager.load_model("revrender/assets/models/ground_flat/ground.obj");
        Entity flat_plane = _scene.create_entity("flat_plane");
        auto& flat_plane_model = flat_plane.addComponent<MeshComponent>(MeshComponent{._model_id=_flat_plane_id});

        auto& transform = flat_plane.getComponent<TransformComponent>();
        transform.setPosition(glm::vec3(0.0F, -5.0F, -2.0F));
        transform.setScale(glm::vec3(8.0F));
        transform.setRotation(glm::vec3(0.0F, 0.0F, 0.0F));

        Entity s_light = _scene.create_spot_light();
        auto& light_comp = s_light.getComponent<SpotLightComponent>();
        light_comp._position = { 0.0,6.0, 6.0};
        light_comp._direction = {0.0, -1.0, -1.0};
        light_comp._color = {1.0, 0.0, 1.0};
        _scene_data._spot_lights.push_back(light_comp);

        Entity d_light = _scene.create_directional_light();
        auto& dirLight = d_light.getComponent<DirectionalLightComponent>();
        dirLight._direction = glm::normalize(glm::vec3(0.0f, -1.0f, -1.0f));
        dirLight._enabled = false;
        _scene_data._directional_light = dirLight;
    }

    // Initializing the shadowmap for directional Light
    ShadowMapSpecs dirspecs = {._type=ShadowMapType::REV_SHADOW_MAP_DIRECTIONAL, ._width=1024, ._height=1024, ._slices=1 };
    _directional_shadow_map = ShadowMap::Create(dirspecs);
    // Initializing the shadowmap for spot light
    ShadowMapSpecs spotspecs = {._type=ShadowMapType::REV_SHADOW_MAP_SPOT, ._width=1024, ._height=1024, ._slices=4};
    _spot_shadow_map = ShadowMap::Create(spotspecs);
    ShadowMapSpecs pointSpecs = {._type=ShadowMapType::REV_SHADOW_MAP_POINT, ._width=512, ._height=512, ._slices=4};
    _point_shadow_map = ShadowMap::Create(pointSpecs);

    // Initializing framebuffer for displaying everything in an imgui window
    FramebufferSpecs specs{};
    specs._attachments = { FramebufferTextureFormat::REV_FB_RGBA16F, FramebufferTextureFormat::REV_FB_INT32, FramebufferTextureFormat::REV_FB_DEPTH32F };
    specs._width = Application::getInstance().getWindow().getWidth();
    specs._height = Application::getInstance().getWindow().getHeight();
    _imgui_fbo = Framebuffer::Create(specs);

    // Initializing the geometry buffer
    FramebufferSpecs gSpecs{};
    gSpecs._attachments = {
        // Albedo/specular
        FramebufferTextureFormat::REV_FB_RGBA8,
        // Normals
        FramebufferTextureFormat::REV_FB_RGBA16F,
        // Position
        FramebufferTextureFormat::REV_FB_RGBA16F,
        // Entity ID for mouse picking
        FramebufferTextureFormat::REV_FB_INT32,
        // Depth
        FramebufferTextureFormat::REV_FB_DEPTH32F
    };
    gSpecs._width = Application::getInstance().getWindow().getWidth();
    gSpecs._height = Application::getInstance().getWindow().getHeight();
    _geometry_fbo = Framebuffer::Create(gSpecs);

    // Timers
    _point_shadow_timer.Init();
    _geom_timer.Init();
    _lighting_timer.Init();
    _post_timer.Init();
}

void SandboxLayer::onEvent(Event& e){
    EventDispatcher ed(e);
    ed.Dispatch<MouseMoved>([this](MouseMoved& event){
        return onMouseMoved(event);
    });
    ed.Dispatch<WindowResizeEvent>([this](WindowResizeEvent& event){
        float aspect = (float)event.getWidth() / (float)event.getHeight();
        _scene_data._camera.setProjection(glm::perspective(glm::radians(60.0F), aspect, 0.1F, 1000.0F));
        return false;
    });
    ed.Dispatch<KeyReleased>([this](KeyReleased& e){
        return onKeyReleased(e);
    });
}

bool SandboxLayer::onKeyReleased(KeyReleased& e){
    if(e.getCode() == Key::REV_KEY_SPACE){
        _viewport_focused = !_viewport_focused;
        if(!_viewport_focused){
            GeneralRenderCalls::toggle_cursor_input_mode(REV_CURSOR_NORMAL);
        }else{
            GeneralRenderCalls::toggle_cursor_input_mode(REV_CURSOR_DISABLED);

            ImGui::FocusWindow(nullptr);
            ImGui::ClearActiveID();

            _firstMouse = true;
        }
        return true;
    }
    return false;
}

bool SandboxLayer::onMouseMoved(MouseMoved& e){
    if(_viewport_focused){
        auto xpos = e.X();
        auto ypos = e.Y();

        if (_firstMouse) {
            _lastMouseX = xpos;
            _lastMouseY = ypos;
            _firstMouse = false;
        }

        float xOffset = xpos - _lastMouseX;
        float yOffset = _lastMouseY - ypos;

        _lastMouseX = xpos;
        _lastMouseY = ypos;

        _scene_data._camera.processMouseMovement(xOffset, yOffset);
        return false;
    }
    return true;

}

void SandboxLayer::onUpdate(float deltaTime){

    if(_viewport_focused){
        if (Input::isKeyPressed(Key::REV_KEY_W))
            _scene_data._camera.processKeyboard(camera_movement::FORWARD, deltaTime);
        if (Input::isKeyPressed(Key::REV_KEY_S))
            _scene_data._camera.processKeyboard(camera_movement::BACKWARD, deltaTime);
        if (Input::isKeyPressed(Key::REV_KEY_A))
            _scene_data._camera.processKeyboard(camera_movement::LEFT, deltaTime);
        if (Input::isKeyPressed(Key::REV_KEY_D))
            _scene_data._camera.processKeyboard(camera_movement::RIGHT, deltaTime);
    }
    // "This may look like it's becoming cluttered,
    //          It is, in fact, becoming very cluttered." - Harry Chauhan, 11 June, 2026, 7:47 P.M.

    // Updating the light transforms
    updateLightTransforms();

    _scene.onUpdate(deltaTime, _scene_data._camera, _render_system, _resource_manager);
    _scene_data._directional_light = _scene.get_directional_light();
    _scene_data._spot_lights = _scene.get_active_spot_lights();
    _scene_data._point_lights = _scene.get_active_point_lights();

    // .====.
    // ||  ||
    // ||===`
    // ||
    // || ASS  for VOXELIZATION
    bool staticDirty = _render_system.CheckStaticSceneDirty();
    if(staticDirty){
        _render_system.voxelizeStaticScene(_resource_manager, _viewport_size.x, _viewport_size.y);
    }
    _render_system.voxelizeDynamicScene(_resource_manager, _viewport_size.x, _viewport_size.y);
    // Only re-compact if static changed OR dynamic objects were actually drawn this frame
    if (staticDirty || _render_system._voxelConfig._hasDynamicObjects) {
        _render_system.compactVoxels(_resource_manager);
    }
    if (staticDirty) {
        _render_system.SetVoxelizationNotDirty();
    }

    bool hasDynamic = _render_system._voxelConfig._hasDynamicObjects;
    bool anyShadowUpdated = staticDirty || hasDynamic;
    bool anyLightChanged = false;

    // This is for directional light shadows
    if(_scene_data._directional_light._enabled){
        glm::mat4 lightSpaceMat = _render_system.CalculateLightSpaceMatrix(_scene_data._directional_light, _scene_data._camera);
        bool dirChanged = (lightSpaceMat != _scene_data._directional_light._light_space_matrix);
        if (dirChanged || staticDirty || hasDynamic) {
            _directional_shadow_map->BindFramebuffer();
                GeneralRenderCalls::clear_depth_buffer_bit_only();
                _scene_data._directional_light._light_space_matrix = lightSpaceMat;
                _render_system.ShadowMappingRenderPass(_resource_manager, lightSpaceMat);
            _directional_shadow_map->UnbindFramebuffer();
            anyShadowUpdated = true;
        }
    }
    // This loop is for the point light shadows
    // So I'm adding somethign called "round robin times slicing" to save some cpu time
    _point_shadow_timer.Begin();
    if(!_scene_data._point_lights.empty()){
        bool bound = false;
        const int facesPerFrame = 2;
        for (int i = 0; i < _scene_data._point_lights.size() && i < 4; i++) {
            auto& pl = _scene_data._point_lights[i];
            if (!pl._enabled) continue;

            auto& cache = _render_system._point_shadow_cache[i];
            bool lightMoved = (pl._position != cache._lastPosition) || (pl._far_plane != cache._lastFarPlane);

            if (lightMoved || staticDirty || hasDynamic) {
                cache._dirty = true;
            }
            if (!cache._dirty) continue;

            if (!_render_system.AnyCasterInSphere(pl._position, pl._far_plane)) {
                cache._dirty = false;
                cache._lastPosition = pl._position;
                cache._lastFarPlane = pl._far_plane;
                continue;
            }

            if (!bound) {
                _point_shadow_map->BindFramebuffer();
                bound = true;
            }

            auto matrices = _render_system.CalculatePointLightSpaceMatrices(pl, pl._far_plane);
            int updated = 0;
            while (updated < facesPerFrame && cache._dirty) {
                int face = cache._nextFace;
                _point_shadow_map->BindLayerTarget(i * 6 + face);
                GeneralRenderCalls::clear_depth_buffer_bit_only();
                _render_system.ShadowMappingRenderPass(_resource_manager, matrices[face]);

                cache._nextFace = (face + 1) % 6;
                updated++;
                if (cache._nextFace == 0) {
                    cache._dirty = false;
                    cache._lastFarPlane = pl._far_plane;
                    cache._lastPosition = pl._position;
                }
            }
            anyShadowUpdated = true;
        }
        if(bound){
            _point_shadow_map->UnbindFramebuffer();
        }
    }
    _point_shadow_timer.End();

    // This loop is for spot light shadows
    if (!_scene_data._spot_lights.empty()) {
        bool bound = false;
        for (int i = 0; i < _scene_data._spot_lights.size() && i < 4; i++) {
            auto& sl = _scene_data._spot_lights[i];
            if (!sl._enabled) continue;

            auto& cache = _render_system._spot_shadow_cache[i];
            bool lightMoved = (sl._position != cache._lastPosition) ||
                            (sl._direction != cache._lastDirection) ||
                            (sl._outer_cutoff != cache._lastOuterCutoff);

            if (!cache._dirty && !lightMoved && !staticDirty && !hasDynamic) {
                sl._light_space_matrix = cache._lastLightSpaceMatrix;
                continue;
            }

            glm::mat4 lightSpaceMat = _render_system.CalculateLightSpaceMatrix(sl, _scene_data._camera);
            if (!bound) {
                _spot_shadow_map->BindFramebuffer();
                bound = true;
            }

            _spot_shadow_map->BindLayerTarget(i);
            GeneralRenderCalls::clear_depth_buffer_bit_only();
            _render_system.ShadowMappingRenderPass(_resource_manager, lightSpaceMat);

            cache._lastPosition = sl._position;
            cache._lastDirection = sl._direction;
            cache._lastOuterCutoff = sl._outer_cutoff;
            cache._lastLightSpaceMatrix = lightSpaceMat;
            cache._dirty = false;

            sl._light_space_matrix = lightSpaceMat;
            anyShadowUpdated = true;
        }

        if (bound) {
            _spot_shadow_map->UnbindFramebuffer();
        }
    }
    _scene_data._directional_shadow_map_id = _directional_shadow_map->GetTextureID();
    _scene_data._spot_shadow_map_id = _spot_shadow_map->GetTextureID();
    _scene_data._point_shadow_map_id = _point_shadow_map->GetTextureID();
    _render_system.uploadLightsUBO(_scene_data);
    // Only call injectLight when a shadow or a light source has been updated in the scene
    if (anyShadowUpdated || anyLightChanged) {
        _render_system.injectLight(_resource_manager, _scene_data);
    }

    if(_probe._dirty){
        _probe.Capture(_resource_manager, _render_system, _scene_data, _sbox);
    }

    auto& window = Application::getInstance().getWindow();

    // .====.       .====.
    // ||  ||       ||  ||
    // ||===`       ||===`
    // ||\\         ||\\
    // || \\ EGULAR || \\ ENDERING

    // .====.
    // ||  ||
    // ||===`
    // ||
    // || ASS  1
    _geom_timer.Begin();
    _geometry_fbo->bind();
        GeneralRenderCalls::clear();
        GeneralRenderCalls::clear_fb_color_attchment(3, -1);
        _render_system.geometryPass(_resource_manager);
    _geometry_fbo->unbind();
    _geom_timer.End();
    // .====.
    // ||  ||
    // ||===`
    // ||
    // || ASS  2
    _imgui_fbo->bind();
        GeneralRenderCalls::clear();
        GeneralRenderCalls::bindTexture(_geometry_fbo->get_color_attachment_id(0), 0);
        GeneralRenderCalls::bindTexture(_geometry_fbo->get_color_attachment_id(1), 1);
        GeneralRenderCalls::bindTexture(_geometry_fbo->get_color_attachment_id(2), 2);

        GeneralRenderCalls::setDepthTest(0);
        _lighting_timer.Begin();
            _render_system.lightingPass(_resource_manager, _scene_data, _use_pbr_lighting, _probe);
        _lighting_timer.End();
        GeneralRenderCalls::setDepthTest(1);

        // .====.
        // ||  ||
        // ||===`
        // ||
        // || ASS  3 (Kinda...)

        GeneralRenderCalls::blitDepthBuffer(
            _geometry_fbo->get_id(),
            _imgui_fbo->get_id(),
            static_cast<uint32_t>(_viewport_size.x),
            static_cast<uint32_t>(_viewport_size.y)
        );

        _sbox->draw(_resource_manager, _scene_data._camera);

        // Debugging purposes only!!
        if(_render_system._voxelConfig._showVoxelDebug){
            _render_system.drawVoxelDebug(_resource_manager, _scene_data._camera);
        }

        // .====.
        // ||  ||
        // ||===`
        // ||
        // || ASS  4 (This one's for all my particles out there man...)
        auto active_particles = _scene.get_active_particle_systems();
        _render_system.particlePass(_resource_manager, _scene_data._camera, active_particles);

        _render_system.ClearRenderQueue();
    _imgui_fbo->unbind();

    PostProcessingContext ctx{};
    ctx._resolution = glm::vec2(_viewport_size.x, _viewport_size.y);
    ctx._time = GeneralRenderCalls::get_time();
    ctx._view = _scene_data._camera.getViewMatrix();
    ctx._projection = _scene_data._camera.getProjectionMatrix();
    ctx._g_albedo_spec = _geometry_fbo->get_color_attachment_id(0);
    ctx._g_normal = _geometry_fbo->get_color_attachment_id(1);
    ctx._g_position = _geometry_fbo->get_color_attachment_id(2);
    _post_timer.Begin();
        _final_scene_texture_id = _postprocessing_system.Execute(_imgui_fbo->get_color_attachment_id(), _resource_manager, ctx);
    _post_timer.End();
}

void SandboxLayer::onRenderGUI() {
    ImGuizmo::BeginFrame();
    ImGui::DockSpaceOverViewport(ImGui::GetID("DockingSpace"), ImGui::GetMainViewport(), ImGuiDockNodeFlags_None);

    drawInspector();

    ImGui::Begin("Performance");
        const auto& stats = _render_system.GetCullStats();
        ImGui::Text("Application Performance: %.3f ms/frame (%.1f FPS)", 1000.0F / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
        ImGui::Text("Point Shadows: %.2f ms", _point_shadow_timer._ms);
        ImGui::Text("Geometry Pass: %.2f ms", _geom_timer._ms);
        ImGui::Text("Lighting Pass: %.2f ms", _lighting_timer._ms);
        ImGui::Text("Post Processing Pass: %.2f ms", _post_timer._ms);
        ImGui::Text("Shadows Drawn: %u \nShadows Culled: %u", stats._shadow_drawn, stats._shadow_culled);
    ImGui::End();

    ImGui::Begin("Post Processing");
        for (const auto& effect : _postprocessing_system.getEffects()) {
            ImGui::PushID(effect.get());
            if (ImGui::CollapsingHeader(effect->getName().c_str())) {
                effect->onRenderGUI();
            }
            ImGui::PopID();
        }
    ImGui::End();

    drawSceneHierarchyPanel();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0.0, 0.0});
    ImGui::Begin("Viewport");
        ImVec2 viewport_panel_size = ImGui::GetContentRegionAvail();
        ImVec2 window_pos = ImGui::GetWindowPos();
        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(window_pos.x, window_pos.y, _viewport_size.x, _viewport_size.y);
        if(viewport_panel_size.x > 0.0F && viewport_panel_size.y > 0.0F){
            if(_viewport_size.x !=viewport_panel_size.x  ||
            _viewport_size.y != viewport_panel_size.y){

                _viewport_size = {
                    viewport_panel_size.x,
                    viewport_panel_size.y
                };

                _imgui_fbo->resize((uint32_t)_viewport_size.x, (uint32_t)_viewport_size.y);
                _geometry_fbo->resize((uint32_t)_viewport_size.x, (uint32_t)_viewport_size.y);
                _postprocessing_system.Resize((uint32_t)_viewport_size.x, (uint32_t)_viewport_size.y);

                float aspect = _viewport_size.x / _viewport_size.y;
                _scene_data._camera.setProjection(glm::perspective(glm::radians(60.0F), aspect, 0.1F, 100.0F));
            }
        }
        uint32_t texID = _final_scene_texture_id;
        ImGui::Image((void*)(intptr_t)texID, ImVec2{ _viewport_size.x, _viewport_size.y }, ImVec2{ 0, 1 }, ImVec2{ 1, 0 });
        colorPicking(*_geometry_fbo);

        // ========   .======.
        //    ||     ||
        //    ||     ||   ===.
        //    ||     ||     ||
        // ======== M `======` UIZMO
        if(_selected_entity_id != entt::null){
            Entity selected_entity = {_selected_entity_id, &_scene};
            if(selected_entity.hasComponent<TransformComponent>()){
                auto& transform = selected_entity.getComponent<TransformComponent>();
                glm::mat4 matrix = transform.getTransform();
                glm::mat4 view = _scene_data._camera.getViewMatrix();
                glm::mat4 projection = _scene_data._camera.getProjectionMatrix();

                ImGuizmo::Manipulate(
                    glm::value_ptr(view), glm::value_ptr(projection),
                    ImGuizmo::OPERATION::TRANSLATE, ImGuizmo::MODE::WORLD,
                    glm::value_ptr(matrix)
                );
                if(ImGuizmo::IsUsing()){
                    glm::vec3 translation, rotation, scale;
                    ImGuizmo::DecomposeMatrixToComponents(
                        glm::value_ptr(matrix),
                        glm::value_ptr(translation),
                        glm::value_ptr(rotation),
                        glm::value_ptr(scale)
                    );

                    transform.setPosition(translation);
                    transform.setRotation(rotation);
                    transform.setScale(scale);
                }
            }
        }
    ImGui::End();
    ImGui::PopStyleVar();

    //     /==/
    //    /  /
    //   /  /
    //  /  /____
    // /_______/ IGHTING
    ImGui::Begin("Lighting Settings");
        ImGui::Checkbox("Use PBR (Cook-Torrance)", &_use_pbr_lighting);
        ImGui::SeparatorText("VXGI Settings");
        auto& vxgi = _render_system._voxelConfig;
        ImGui::SliderFloat("VXGI Indirect Lighting Intensity", &vxgi._GIIntensity, 0.0f, 5.0F);
        ImGui::Separator();
        ImGui::Text("Grid Bounds");
        if (ImGui::DragFloat3("Grid Min", glm::value_ptr(vxgi._gridMin), 0.5f)) {
            vxgi._dirty = true;
        }
        if (ImGui::DragFloat3("Grid Max", glm::value_ptr(vxgi._gridMax), 0.5f)) {
            vxgi._dirty = true;
        }

        ImGui::Separator();
        const int resolutions[] = { 32, 64, 128, 256 };
        const char* resLabels[] = { "32", "64", "128", "256" };
        int currentIdx = 1; // default 64
        for (int i = 0; i < 4; ++i) {
            if (vxgi._resolution == resolutions[i]) currentIdx = i;
        }
        if (ImGui::Combo("Resolution", &currentIdx, resLabels, IM_ARRAYSIZE(resLabels))) {
            _render_system.resizeVoxelGrid(resolutions[currentIdx]);
        }

        ImGui::Separator();
        ImGui::Text("Occupied Voxels: %u", vxgi._occupiedCount);
        if (ImGui::Button("Force Re-Voxelize")) {
            vxgi._dirty = true;
        }
        ImGui::Separator();
        if (ImGui::Button("Toggle Directional Light")) {
            auto view = _scene.get_registry().view<DirectionalLightComponent>();
            for (auto e : view) {
                auto& dl = view.get<DirectionalLightComponent>(e);
                dl._enabled = !dl._enabled;
            }
        }
        ImGui::SeparatorText("Reflection Probe");
        bool probeChanged = false;
        probeChanged |= ImGui::DragFloat3("Probe Position", glm::value_ptr(_probe._position), 0.1F);
        probeChanged |= ImGui::DragFloat3("Probe Box Min", glm::value_ptr(_probe._boxMin), 0.5F);
        probeChanged |= ImGui::DragFloat3("Probe Box Max", glm::value_ptr(_probe._boxMax), 0.5F);
        if (probeChanged || ImGui::Button("Re-bake Probe")) {
            _probe._dirty = true;
        }
    ImGui::End();

    // .=========.
    // ||
    // ||=======||
    //          ||
    // `=========` KYBOX
    ImGui::Begin("SKYBOX Settings");
        static std::vector<fs::path> skybox_folders;
        static bool scanned = false;
        if (!scanned) {
            const fs::path skybox_root = "revrender/assets/skybox";
            if (fs::exists(skybox_root) && fs::is_directory(skybox_root)) {
                for (const auto& entry : fs::directory_iterator(skybox_root)) {
                    if (entry.is_directory()) {
                        skybox_folders.push_back(entry.path());
                    }
                }
            }
            scanned = true;
        }
        const std::string current_label = _sbox ? _sbox->_name : "None";
        if (ImGui::BeginCombo("Active Skybox", current_label.c_str())) {
            for (const auto& folder : skybox_folders) {
                std::string name = folder.filename().string();
                bool is_selected = (_sbox && _sbox->_name == name);
                if (ImGui::Selectable(name.c_str(), is_selected)) {
                    auto faces = ResolveSkyboxFaces(folder);
                    std::cout << "[Skybox] Clicked '" << name << "', found " << faces.size() << "/6 faces\n";
                    if (faces.size() == 6 && _sbox) {
                        _sbox->setCubemap(_resource_manager, name, faces);
                    }
                }
                if (is_selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        static char custom_skybox_path[256] = "revrender/assets/skybox/";
        ImGui::InputTextWithHint("##CustomSkybox", "revrender/assets/skybox/...", custom_skybox_path, sizeof(custom_skybox_path));
        ImGui::SameLine();
        if (ImGui::Button("Add Skybox")) {
            fs::path folder(custom_skybox_path);
            auto faces = ResolveSkyboxFaces(folder);
            if (faces.size() == 6 && _sbox) {
                std::string name = folder.filename().string();
                bool exists = false;
                for (const auto& f : skybox_folders) {
                    if (f == folder) { exists = true; break; }
                }
                if (!exists) skybox_folders.push_back(folder);
                _sbox->setCubemap(_resource_manager, name, faces);
            } else {
                std::cerr << "[Skybox] Folder missing required faces (right/left/top/bottom/back/front): " << folder << "\n";
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Refresh")) {
            scanned = false;
            skybox_folders.clear();
        }
    ImGui::End();

    ImGui::Begin("Debug");
        ImGui::Checkbox("Show Debug Voxels", &_render_system._voxelConfig._showVoxelDebug);
    ImGui::End();
}

void SandboxLayer::drawInspector(){
    ImGui::Begin("Inspector");
        if(_selected_entity_id != entt::null){
            Entity selected_entity = { _selected_entity_id, &_scene };

            if (selected_entity.hasComponent<TagComponent>()) {
                auto& tag = selected_entity.getComponent<TagComponent>()._tag;
                ImGui::Text("Entity: %s", tag.c_str());
                ImGui::Separator();
            }

            if (selected_entity.hasComponent<SpotLightComponent>()) {
                if (ImGui::CollapsingHeader("Spot Light Configuration", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& light = selected_entity.getComponent<SpotLightComponent>();

                    ImGui::Checkbox("Enabled##SpotLight", &light._enabled);

                    ImGui::ColorEdit3("Color", glm::value_ptr(light._color));

                    ImGui::Spacing();
                    ImGui::Text("Light Strengths");
                    ImGui::SliderFloat("Ambient", &light._ambient, 0.0f, 1.0f);
                    ImGui::SliderFloat("Diffuse", &light._diffuse, 0.0f, 1.0f);
                    ImGui::SliderFloat("Specular", &light._specular, 0.0f, 1.0f);

                    ImGui::Spacing();
                    ImGui::Text("Attenuation (Distance Falloff)");
                    ImGui::SliderFloat("Constant", &light._constant, 0.0f, 1.0f);
                    ImGui::SliderFloat("Linear", &light._linear, 0.0f, 1.0f);
                    ImGui::SliderFloat("Quadratic", &light._quadratic, 0.0f, 2.0f);

                    ImGui::Spacing();
                    ImGui::Text("Cone Angles");
                    ImGui::SliderFloat("Inner Cutoff", &light._inner_cutoff, 0.0f, 90.0f);
                    ImGui::SliderFloat("Outer Cutoff", &light._outer_cutoff, 0.0f, 90.0f);
                }
            }

            if (selected_entity.hasComponent<PointLightComponent>()) {
                if (ImGui::CollapsingHeader("Point Light Configuration", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& light = selected_entity.getComponent<PointLightComponent>();

                    ImGui::Checkbox("Enabled##SpotLight", &light._enabled);

                    ImGui::ColorEdit3("Color", glm::value_ptr(light._color));

                    ImGui::Spacing();
                    ImGui::Text("Light Strengths");
                    ImGui::SliderFloat("Ambient", &light._ambient, 0.0f, 1.0f);
                    ImGui::SliderFloat("Diffuse", &light._diffuse, 0.0f, 1.0f);
                    ImGui::SliderFloat("Specular", &light._specular, 0.0f, 1.0f);

                    ImGui::Spacing();
                    ImGui::Text("Attenuation (Distance Falloff)");
                    ImGui::SliderFloat("Constant", &light._constant, 0.0f, 1.0f);
                    ImGui::SliderFloat("Linear", &light._linear, 0.0f, 1.0f);
                    ImGui::SliderFloat("Quadratic", &light._quadratic, 0.0f, 2.0f);

                    ImGui::Spacing();
                    ImGui::Text("Other");
                    ImGui::SliderFloat("Far Plane Value", &light._far_plane, 0.0f, 100.0F);
                }
            }

            if (selected_entity.hasComponent<DirectionalLightComponent>()) {
                if (ImGui::CollapsingHeader("Directional Light Configuration", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& dir_light = selected_entity.getComponent<DirectionalLightComponent>();

                    ImGui::Checkbox("Enabled##DirectionalLight", &dir_light._enabled);

                    ImGui::ColorEdit3("Color", glm::value_ptr(dir_light._color));
                    ImGui::SliderFloat("Ambient", &dir_light._ambient, 0.0f, 1.0f);
                    ImGui::SliderFloat("Diffuse", &dir_light._diffuse, 0.0f, 1.0f);
                }
            }

            if (selected_entity.hasComponent<ParticleSystem>()) {
                if (ImGui::CollapsingHeader("Particle System Configuration", ImGuiTreeNodeFlags_DefaultOpen)) {
                    auto& ps = selected_entity.getComponent<ParticleSystem>();
                    auto& props = ps.GetEmitterProperties();

                    bool additive = ps.IsAdditive();
                    if (ImGui::Checkbox("Additive Blending", &additive)) {
                        ps.SetAdditive(additive);
                    }

                    ImGui::Spacing();
                    ImGui::Text("Emission");
                    ImGui::SliderFloat("Spawn Rate", &props._spawnRate, 0.0f, 500.0f);
                    ImGui::SliderFloat("Lifetime", &props._lifetime, 0.1f, 20.0f);

                    ImGui::Spacing();
                    ImGui::Text("Physics");
                    ImGui::SliderFloat("Gravity", &props._gravity, -20.0f, 20.0f);

                    ImGui::Spacing();
                    ImGui::Text("Color Over Lifetime");
                    ImGui::ColorEdit4("Start Color", glm::value_ptr(props._startColor));
                    ImGui::ColorEdit4("End Color", glm::value_ptr(props._endColor));
                }
            }

            if (selected_entity.hasComponent<MeshComponent>()){
                if(ImGui::CollapsingHeader("Mesh & Materials", ImGuiTreeNodeFlags_DefaultOpen)){
                    auto& mesh_comp = selected_entity.getComponent<MeshComponent>();
                    const Model& mdl = _resource_manager.get_model(mesh_comp._model_id);

                    ImGui::Text("Model ID: %u", mesh_comp._model_id);
                    ImGui::Text("Materials: %zu", mdl._material_ids.size());
                    ImGui::Separator();
                    std::unordered_set<uint32_t> used_mat_indices;
                    for (const auto& mesh : mdl._meshes) {
                        used_mat_indices.insert(mesh._material_idx);
                    }
                    for (size_t i = 0; i < mdl._material_ids.size(); i++) {
                        if (!used_mat_indices.contains(static_cast<uint32_t>(i))) continue;
                        uint32_t mat_id = mdl._material_ids[i];
                        Material& mat = _resource_manager.get_material_mutable(mat_id);

                        ImGui::PushID(static_cast<int>(mat_id));
                        std::string label = "Material " + std::to_string(i) + " (ID: " + std::to_string(mat_id) + ")";
                        if (ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::ColorEdit3("Base Color", &mat._base_color[0]);
                            ImGui::SliderFloat("Roughness", &mat._roughness, 0.04f, 1.0f);
                            ImGui::SliderFloat("Metalness", &mat._metalness, 0.0f, 1.0f);
                            ImGui::Checkbox("Use Roughness Map", &mat._has_roughness_map);
                            ImGui::Checkbox("Use Metalness Map", &mat._has_metalness_map);

                            ImGui::TextDisabled("Tex IDs -> Diffuse: %u | Rough: %u | Metal: %u | Normal: %u",
                                mat._diffuse_texture, mat._roughness_texture, mat._metalness_texture, mat._normal_texture);
                            ImGui::TreePop();
                        }
                        ImGui::PopID();
                    }
                }
            }
        }else{
            ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Select an entity in the Hierarchy to view its properties.");
        }
    ImGui::End();
}

void SandboxLayer::drawSceneHierarchyPanel(){
    ImGui::Begin("Scene Hierarchy");
        if (ImGui::Button("Save Scene")) {
            SceneSerializer::Save("revrender/assets/scenes/default.json", _scene, _resource_manager, _render_system._voxelConfig, _sbox, &_postprocessing_system);
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Scene")) {
            _selected_entity_id = entt::null;
            SceneSerializer::Load("revrender/assets/scenes/default.json", _scene, _resource_manager, _render_system, _sbox, &_postprocessing_system);
            for (auto& c : _render_system._point_shadow_cache) c._dirty = true;
        }

        static bool open_model_menu = false;
        static bool open_particle_menu = false;
        if(ImGui::BeginPopupContextWindow("Menu", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)){
            if(ImGui::MenuItem("Create Empty Entity")){
                Entity new_ent = _scene.create_entity("New Entity");
                _selected_entity_id = new_ent.getEntityID();
            }
            if(ImGui::MenuItem("Create Spot Light")){
                Entity new_ent = _scene.create_spot_light();
                _selected_entity_id = new_ent.getEntityID();
            }
            if(ImGui::MenuItem("Create Point Light")){
                Entity new_ent = _scene.create_point_light();
                _selected_entity_id = new_ent.getEntityID();
            }
            if(ImGui::MenuItem("Create 3D Object")){
                open_model_menu = true;
            }
            if(ImGui::MenuItem("Create ParticleSystem")){
                open_particle_menu = true;
            }

            ImGui::EndPopup();
        }

        if(open_model_menu){
            ImGui::OpenPopup("Load 3D Model");
            open_model_menu = false;
        }

        if(open_particle_menu){
            ImGui::OpenPopup("Create ParticleSystem");
            open_particle_menu = false;
        }
        // MODAL FOR 3D MODEL CREATION
        if (ImGui::BeginPopupModal("Load 3D Model", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
            static char name_buf[128] = "New Model";
            static char path_buf[256] = "revrender/assets/models/";
            static std::string browser_dir = "revrender/assets/models";
            static std::string browser_selected;
            static bool open_model_browser = false;
            ImGui::InputText("Entity Name", name_buf, IM_ARRAYSIZE(name_buf));
            ImGui::InputText("File Path", path_buf, IM_ARRAYSIZE(path_buf));

            ImGui::SameLine();
            if (ImGui::Button("Browse...")) {
                open_model_browser = true;
            }

            if (open_model_browser) {
                ImGui::Separator();
                ImGui::Text("Dir: %s", browser_dir.c_str());

                if (ImGui::Button(".. (Up)")) {
                    fs::path parent = fs::path(browser_dir).parent_path();
                    if (!parent.empty()) browser_dir = parent.string();
                }

                ImGui::BeginChild("FileList", ImVec2(480, 220), true);
                if (fs::exists(browser_dir) && fs::is_directory(browser_dir)) {
                    for (const auto& entry : fs::directory_iterator(browser_dir)) {
                        const auto& p = entry.path();
                        std::string name = p.filename().string();

                        if (entry.is_directory()) {
                            if (ImGui::Selectable(("[DIR] " + name).c_str(), false)) {
                                browser_dir = p.string();
                            }
                        } else {
                            std::string ext = p.extension().string();
                            if (ext != ".obj" && ext != ".gltf" && ext != ".glb" && ext != ".fbx") continue;

                            if (ImGui::Selectable(name.c_str(), browser_selected == p.string())) {
                                browser_selected = p.string();
                                std::strncpy(path_buf, browser_selected.c_str(), sizeof(path_buf) - 1);
                                path_buf[sizeof(path_buf) - 1] = '\0';
                            }
                        }
                    }
                }
                ImGui::EndChild();

                if (ImGui::Button("Done")) {
                    open_model_browser = false;
                }
                ImGui::Separator();
            }

            if (ImGui::Button("Load", ImVec2(120, 0))) {
                Entity new_model = _scene.create_3d_model(
                    _resource_manager,
                    std::string(name_buf),
                    std::string(path_buf)
                );
                _selected_entity_id = new_model.getEntityID();

                ImGui::CloseCurrentPopup();
            }

            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        // MODAL FOR PARTICLE SYSTEM CREATION
        if (ImGui::BeginPopupModal("Create ParticleSystem", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
            static char name_buf[128] = "New Particle Emitter";
            static glm::vec3 position = { 0.0f, 0.0f, 0.0f };
            static EmitterProperties props = {
                ._spawnRate  = 25.0f,
                ._startColor = glm::vec4(1.0f, 0.6f, 0.1f, 1.0f),
                ._endColor   = glm::vec4(0.8f, 0.1f, 0.0f, 0.0f),
                ._lifetime   = 2.0f,
                ._gravity    = 2.0f
            };
            static bool additive = false;
            static int max_particles = 1000;
            static char shader_name_buf[128] = "particle_shader";

            ImGui::InputText("Entity Name", name_buf, IM_ARRAYSIZE(name_buf));
            ImGui::InputText("Shader Name", shader_name_buf, IM_ARRAYSIZE(shader_name_buf));
            ImGui::DragFloat3("Position", glm::value_ptr(position), 0.1f);

            ImGui::Separator();

            ImGui::SliderFloat("Spawn Rate", &props._spawnRate, 1.0f, 500.0f);
            ImGui::SliderFloat("Lifetime", &props._lifetime, 0.1f, 20.0f);
            ImGui::SliderFloat("Gravity", &props._gravity, -20.0f, 20.0f);
            ImGui::ColorEdit4("Start Color", glm::value_ptr(props._startColor));
            ImGui::ColorEdit4("End Color", glm::value_ptr(props._endColor));

            ImGui::Separator();

            ImGui::Checkbox("Additive Blending", &additive);
            ImGui::InputInt("Max Particles", &max_particles);
            if (max_particles < 1) max_particles = 1;

            ImGui::Separator();

            if (ImGui::Button("Create", ImVec2(120, 0))) {
                auto shader = _resource_manager.get_shader(std::string(shader_name_buf));
                uint32_t shader_id = shader ? shader->_id : 0;

                ParticleSystemDesc desc{
                    .name          = std::string(name_buf),
                    .position      = position,
                    .props         = props,
                    .shader_id     = shader_id,
                    .additive      = additive,
                    .max_particles = max_particles
                };

                Entity new_ps = _scene.create_particle_system(desc);
                _selected_entity_id = new_ps.getEntityID();
                ImGui::CloseCurrentPopup();
            }

            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120, 0))) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }
        entt::entity entity_to_delete = entt::null;
        auto view = _scene.get_registry().view<TagComponent>();
        for(auto entityID : view){
            auto& tag = view.get<TagComponent>(entityID);
            bool isSelected = (_selected_entity_id == entityID);
            ImGui::PushID(static_cast<int>(entityID));
            if(ImGui::Selectable(tag._tag.c_str(), isSelected)){
                _selected_entity_id = entityID;
            }

            if (ImGui::BeginPopupContextItem()) {
                if (ImGui::MenuItem("Delete Entity")) {
                    entity_to_delete = entityID;
                }
                ImGui::EndPopup();
            }
            ImGui::PopID();
        }

        if(entity_to_delete != entt::null){
            if (_selected_entity_id == entity_to_delete) {
                _selected_entity_id = entt::null;
            }
            _scene.get_registry().destroy(entity_to_delete);
            _render_system.SetVoxelizationDirty(); // force VXGI to clear the deleted mesh
        }
    ImGui::End();
}

void SandboxLayer::updateLightTransforms(){
    // syncing the spot lights
    auto spt_view = _scene.get_registry().view<TransformComponent, SpotLightComponent>();
    for(auto entity : spt_view){
        auto& transform = spt_view.get<TransformComponent>(entity);
        auto& sptLight = spt_view.get<SpotLightComponent>(entity);

        sptLight._position = transform.GetPosition();
        glm::mat4 model_matrix = transform.getTransform();
        glm::vec3 default_forward = glm::vec3(0.0f, 0.0f, -1.0f);
        sptLight._direction = glm::normalize(glm::vec3(model_matrix * glm::vec4(default_forward, 0.0f)));
    }
    // Syncing the directional llights
    auto dir_view = _scene.get_registry().view<TransformComponent, DirectionalLightComponent>();
    for (auto entity : dir_view) {
        auto& transform = dir_view.get<TransformComponent>(entity);
        auto& dir_light = dir_view.get<DirectionalLightComponent>(entity);

        glm::mat4 model_matrix = transform.getTransform();
        glm::vec3 default_forward = glm::vec3(0.0f, 0.0f, -1.0f);

        dir_light._direction = glm::normalize(glm::vec3(model_matrix * glm::vec4(default_forward, 0.0f)));
    }
    // Syncing the Point Lights
    auto pnt_view = _scene.get_registry().view<TransformComponent, PointLightComponent>();
    for(auto entity : pnt_view){
        auto& transform = pnt_view.get<TransformComponent>(entity);
        auto& pnt_light = pnt_view.get<PointLightComponent>(entity);

        pnt_light._position = transform.GetPosition();
        glm::mat4 model_matrix = transform.getTransform();
    }
}
