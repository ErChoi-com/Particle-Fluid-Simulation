// raycasting.h - Ray casting system types and functions
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "config.h"

// ============================================================================
// RAY CASTING TYPES
// ============================================================================

enum class RayMode {
    NONE,       // No ray interaction (camera rotation)
    SELECT,     // Select/highlight particles
    PUSH,       // Push particles away from ray
    PULL,       // Pull particles toward ray
    EXPLODE,    // Explosion force from click point
    VORTEX      // Swirl particles around ray
};

// Global ray casting state
extern RayMode currentRayMode;
extern int selectedParticleIndex;
extern glm::vec3 rayOrigin;
extern glm::vec3 rayDirection;
extern glm::vec3 lastHitPoint;
extern bool rayActive;
extern float rayForceStrength;
extern float rayRadius;
extern bool showRayDebug;

// ============================================================================
// RAY INTERSECTION FUNCTIONS
// ============================================================================

// Ray-sphere intersection test
inline bool raySphereIntersect(const glm::vec3& rayOrig, const glm::vec3& rayDir, 
                               const glm::vec3& sphereCenter, float sphereRadius, 
                               float& t) {
    glm::vec3 oc = rayOrig - sphereCenter;
    float a = glm::dot(rayDir, rayDir);
    float b = 2.0f * glm::dot(oc, rayDir);
    float c = glm::dot(oc, oc) - sphereRadius * sphereRadius;
    float discriminant = b * b - 4 * a * c;
    
    if (discriminant < 0) return false;
    
    t = (-b - sqrt(discriminant)) / (2.0f * a);
    return t > 0;
}

// Ray-AABB (box) intersection
inline bool rayBoxIntersect(const glm::vec3& rayOrig, const glm::vec3& rayDir,
                            const glm::vec3& boxMin, const glm::vec3& boxMax,
                            float& tMin, float& tMax) {
    glm::vec3 invDir = 1.0f / rayDir;
    glm::vec3 t1 = (boxMin - rayOrig) * invDir;
    glm::vec3 t2 = (boxMax - rayOrig) * invDir;
    
    glm::vec3 tmin = glm::min(t1, t2);
    glm::vec3 tmax = glm::max(t1, t2);
    
    tMin = glm::max(glm::max(tmin.x, tmin.y), tmin.z);
    tMax = glm::min(glm::min(tmax.x, tmax.y), tmax.z);
    
    return tMax >= tMin && tMax > 0;
}

// Get closest point on ray to a given point
inline glm::vec3 closestPointOnRay(const glm::vec3& rayOrig, const glm::vec3& rayDir, 
                                   const glm::vec3& point) {
    float t = glm::dot(point - rayOrig, rayDir);
    t = glm::max(0.0f, t);  // Clamp to ray start
    return rayOrig + rayDir * t;
}

// Distance from point to ray
inline float pointToRayDistance(const glm::vec3& rayOrig, const glm::vec3& rayDir, 
                                const glm::vec3& point) {
    glm::vec3 closest = closestPointOnRay(rayOrig, rayDir, point);
    return glm::distance(point, closest);
}

// Screen to world ray conversion
inline void screenToWorldRay(double mouseX, double mouseY, int screenWidth, int screenHeight,
                             const glm::mat4& view, const glm::mat4& projection,
                             glm::vec3& outOrigin, glm::vec3& outDirection) {
    // Convert mouse coordinates to normalized device coordinates
    float x = (2.0f * (float)mouseX) / screenWidth - 1.0f;
    float y = 1.0f - (2.0f * (float)mouseY) / screenHeight;
    
    // Ray in clip space
    glm::vec4 rayClip(x, y, -1.0f, 1.0f);
    
    // Transform to eye space
    glm::mat4 invProjection = glm::inverse(projection);
    glm::vec4 rayEye = invProjection * rayClip;
    rayEye = glm::vec4(rayEye.x, rayEye.y, -1.0f, 0.0f);
    
    // Transform to world space
    glm::mat4 invView = glm::inverse(view);
    glm::vec4 rayWorld = invView * rayEye;
    outDirection = glm::normalize(glm::vec3(rayWorld));
    
    // Ray origin is the camera position
    outOrigin = glm::vec3(invView[3]);
}
