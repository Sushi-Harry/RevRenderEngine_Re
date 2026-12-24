
#include "glad/glad.h"
#include "opengl_ssbo.hpp"

opengl_ssbo::opengl_ssbo(uint32_t size, const void* data){
    glGenBuffers(1, &_id);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, _id);
    glBufferData(GL_SHADER_STORAGE_BUFFER, size, data, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

opengl_ssbo::~opengl_ssbo(){
    glDeleteBuffers(1, &_id);
}

void opengl_ssbo::bind(uint32_t bindingSlot) const{
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, bindingSlot, _id);
}

void opengl_ssbo::unbind() const{
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

void opengl_ssbo::setData(const void *data, uint32_t size, uint32_t offset){
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, _id);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, offset, size, data);
}

void opengl_ssbo::getData(void *out_data, uint32_t size, uint32_t offset) const{
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, _id);
    glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, offset, size, out_data);
}


std::shared_ptr<ShaderStorageBuffer> ShaderStorageBuffer::Create(uint32_t size, const void *data){
    return std::make_shared<opengl_ssbo>(size, data);
}
