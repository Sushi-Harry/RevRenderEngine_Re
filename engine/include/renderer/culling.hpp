#pragma once

#include <array>
#include <limits>
#include "glm/glm.hpp"
#include "glm/gtc/matrix_access.hpp"


struct AABB{
    glm::vec3 _min = glm::vec3(std::numeric_limits<float>::max());
    glm::vec3 _max = glm::vec3(std::numeric_limits<float>::lowest());

    void Expand(const glm::vec3& point){
        _min = glm::min(_min, point);
        _max = glm::max(_max, point);
    }

    bool IsValid() const {
        return _min.x <= _max.x && _min.y <= _max.y && _min.z <= _max.z;
    }

    AABB Transform(const glm::mat4& model_matrix) const {
        if(!IsValid()) return {};
        const glm::vec3 local_center = 0.5F * (_min + _max);
        const glm::vec3 local_extents = 0.5F * (_max - _min);

        const glm::vec3 world_center = glm::vec3(model_matrix * glm::vec4(local_center, 1.0F));
        const glm::vec3 world_extents =
            glm::abs(glm::vec3(model_matrix[0])) * local_extents.x +
            glm::abs(glm::vec3(model_matrix[1])) * local_extents.y +
            glm::abs(glm::vec3(model_matrix[2])) * local_extents.z;

        return {
            ._min = world_center - world_extents,
            ._max = world_center + world_extents
        };
    }
};

inline bool SphereIntersectsAABB(const glm::vec3& center, float radius, const AABB& aabb){
    if(!aabb.IsValid()) return true;

    const glm::vec3 closest = glm::clamp(center, aabb._min, aabb._max);
    const glm::vec3 delta = closest - center;
    return glm::dot(delta, delta) <= (radius * radius);
}

struct Frustum{
    // basic 3d plane. 3d geometry is so ass bro istg
    // normal(xyz) + distance(w), pointing inward: dot(n, p) + w >= 0 is inside
    std::array<glm::vec4, 6> _planes{};

    // grib hartmann extraction
    // Basaically what it does is that it just extracts all 6 view frustum planes from a given clip space matrix by adding and subtracting matrix rows

    static Frustum FromMatrix(const glm::mat4& vp){
        // getting the rows from the matrix
        const glm::vec4 r0 = glm::row(vp, 0);
        const glm::vec4 r1 = glm::row(vp, 1);
        const glm::vec4 r2 = glm::row(vp, 2);
        const glm::vec4 r3 = glm::row(vp, 3);

        Frustum f;
        f._planes = {
            //Left
            r3 + r0,
            // Right
            r3 - r0,
            // Bottom
            r3 + r1,
            // Top
            r3 - r1,
            // Near
            r3 + r2,
            // Far
            r3 - r2
        };

        for(auto& plane : f._planes){
            const float len = glm::length(glm::vec3(plane));
            if(len > 0.0F){
                plane /= len;
            }
        }

        return f;
    }

    bool IntersectsAABB(const AABB& aabb) const {
        if(!aabb.IsValid()) return true;

        for(const auto& plane : _planes){
            const glm::vec3 p(
                plane.x >= 0.0F ? aabb._max.x : aabb._min.x,
                plane.y >= 0.0F ? aabb._max.y : aabb._min.y,
                plane.z >= 0.0F ? aabb._max.z : aabb._min.z
            );
            if(glm::dot(glm::vec3(plane), p) + plane.w < 0.0F){
                return false;
            }
        }
        return true;
    }
};
