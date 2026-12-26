#include "opengl_dispatch_indirect_buffer.hpp"

std::shared_ptr<DispatchIndirectBuffer> DispatchIndirectBuffer::Create(const DispatchIndirectCommand &initialCmd){
    return std::make_shared<opengl_dispatch_indirect_buffer>(initialCmd);
}

opengl_dispatch_indirect_buffer::opengl_dispatch_indirect_buffer(const DispatchIndirectCommand& initialCmd){
    glGenBuffers(1, &_id);
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, _id);
    glBufferData(GL_DISPATCH_INDIRECT_BUFFER, sizeof(DispatchIndirectCommand), &initialCmd, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, 0);
}

opengl_dispatch_indirect_buffer::~opengl_dispatch_indirect_buffer(){
    glDeleteBuffers(1, &_id);
}

void opengl_dispatch_indirect_buffer::bind() const {
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, _id);
}

void opengl_dispatch_indirect_buffer::unbind() const {
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, 0);
}

void opengl_dispatch_indirect_buffer::bindAsSSBO(uint32_t binding_point) const{
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding_point, _id);
}

void opengl_dispatch_indirect_buffer::setData(const DispatchIndirectCommand &cmd){
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, _id);
    glBufferSubData(GL_DISPATCH_INDIRECT_BUFFER, 0, sizeof(DispatchIndirectCommand), &cmd);
    glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, 0);
}

uint32_t opengl_dispatch_indirect_buffer::getID() const { return _id; }
