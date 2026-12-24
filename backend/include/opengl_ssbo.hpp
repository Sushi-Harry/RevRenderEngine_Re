#pragma once

#include "renderer/ssbo.hpp"
class opengl_ssbo : public ShaderStorageBuffer{
public:
    opengl_ssbo(uint32_t size, const void* data);
    ~opengl_ssbo();

    void bind(uint32_t bindingSlot) const override;
    void unbind() const override;
    void setData(const void* data, uint32_t size, uint32_t offset = 0) override;
    void getData(void* out_data, uint32_t size, uint32_t offset = 0) const override;

public:
    uint32_t _id;
};
