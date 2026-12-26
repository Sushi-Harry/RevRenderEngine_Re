
#pragma once
#include <cstdint>
#include <memory>

struct DispatchIndirectCommand {
    uint32_t num_groups_x = 1;
    uint32_t num_groups_y = 1;
    uint32_t num_groups_z = 1;
};

class DispatchIndirectBuffer{
public:
    virtual ~DispatchIndirectBuffer() = default;

    virtual void bind() const = 0;
    virtual void unbind() const = 0;

    virtual void bindAsSSBO(uint32_t binding_point) const = 0;
    virtual void setData(const DispatchIndirectCommand& cmd) = 0;
    virtual uint32_t getID() const = 0;

    static std::shared_ptr<DispatchIndirectBuffer> Create(const DispatchIndirectCommand& initialCmd = {});
};
