#pragma once
#include "glad/glad.h"

struct GPUTimer{
    uint32_t _start[3]{}, _end[3]{};
    int _write = 0;
    int _frames = 0;
    float _ms = 0.0F;

    void Init(){
        glCreateQueries(GL_TIMESTAMP, 3, _start);
        glCreateQueries(GL_TIMESTAMP, 3, _end);
    }

    void Shutdown(){
        glDeleteQueries(3, _start);
        glDeleteQueries(3, _end);
    }

    void Begin(){
        glQueryCounter(_start[_write], GL_TIMESTAMP);
    }

    void End(){
        glQueryCounter(_end[_write], GL_TIMESTAMP);
        if(_frames >= 2){
            int read = (_write + 1) % 3;
            GLint available = 0;
            glGetQueryObjectiv(_end[read], GL_QUERY_RESULT_AVAILABLE, &available);
            if(available){
                GLuint64 t0 = 0, t1 = 0;
                glGetQueryObjectui64v(_start[read], GL_QUERY_RESULT, &t0);
                glGetQueryObjectui64v(_end[read], GL_QUERY_RESULT, &t1);
                _ms = static_cast<float>(t1 - t0) / 1000000.0F;
            }
        }
        _write = (_write + 1) % 3;
        if(_frames < 2) _frames++;
    }
};
