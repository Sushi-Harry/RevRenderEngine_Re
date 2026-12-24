#pragma once

#include <cstdint>
#include <memory>
class ShaderStorageBuffer{
public:
    virtual ~ShaderStorageBuffer() = default;

    virtual void bind(uint32_t bindingSlot) const = 0;
    virtual void unbind() const = 0;
    virtual void setData(const void* data, uint32_t size, uint32_t offset = 0) = 0;
    virtual void getData(void* out_data, uint32_t size, uint32_t offset = 0) const = 0;

    static std::shared_ptr<ShaderStorageBuffer> Create(uint32_t size, const void* data = nullptr);
};
