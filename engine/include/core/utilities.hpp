#pragma once
#include <cstdint>
#include <cstdlib>

enum TextureSlots : uint32_t {
    // This is not global. This will be used per-model
    REV_MATERIAL_DIFFUSE = 0,
    REV_MATERIAL_SPECULAR = 1,
    REV_MATERIAL_NORMAL = 2,

    // This is global data
    REV_SHADOWMAP_DIRECTIONAL = 3,
    REV_SHADOWMAP_SPOTLIGHT = 4,
    REV_SHADOWMAP_POINTLIGHT = 5,
    REV_ENVIRONMENT_SKYBOX = 6,
};

enum CursorInputMode : uint8_t{
    REV_CURSOR_DISABLED,
    REV_CURSOR_NORMAL,
};

// This function generates a random float in the range [-1.0F, 1.0F]
static float RandomFloat(){
    return ((static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0F) - 1.0F;
}
