#pragma once
#include <cstdint>
#include <cstdlib>

enum TextureSlots : uint32_t {
    // This is not global. This will be used per-model
    REV_MATERIAL_DIFFUSE   = 0,
    REV_MATERIAL_ROUGHNESS = 1,
    REV_MATERIAL_METALNESS = 2,
    REV_MATERIAL_NORMAL    = 3,

    // This is global data
    REV_SHADOWMAP_DIRECTIONAL = 4,
    REV_SHADOWMAP_SPOTLIGHT = 5,
    REV_SHADOWMAP_POINTLIGHT = 6,
    REV_ENVIRONMENT_SKYBOX = 7,
};

enum CursorInputMode : uint8_t{
    REV_CURSOR_DISABLED,
    REV_CURSOR_NORMAL,
};

// This function generates a random float in the range [-1.0F, 1.0F]
static float RandomFloat(){
    return ((static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0F) - 1.0F;
}
