#pragma once

#include "renderer/dispatch_indirect_buffer.hpp"
#include "glad/glad.h"

class opengl_dispatch_indirect_buffer : public DispatchIndirectBuffer{
public:
    ~opengl_dispatch_indirect_buffer();

    opengl_dispatch_indirect_buffer(const DispatchIndirectCommand& initialCmd);

    void bind() const override;
    void unbind() const override;
    void bindAsSSBO(uint32_t binding_point) const override;
    void setData(const DispatchIndirectCommand& cmd) override;
    uint32_t getID() const override;

private:
    uint32_t _id;
};
