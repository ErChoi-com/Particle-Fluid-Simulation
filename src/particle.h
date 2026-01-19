// particle.h - Particle struct definition
#pragma once

#include <glm/glm.hpp>
#include <random>
#include "config.h"

// ============================================================================
// PARTICLE STRUCT
// ============================================================================

struct Particle {
    glm::vec3 position;
    glm::vec3 velocity;
    glm::vec3 acceleration;
    glm::vec3 color;
    float mass;
    float density;
    float pressure;
    bool isColliding;

    Particle(float x, float y, float z) 
        : position(x, y, z), velocity(0.0f), acceleration(0.0f),
          color(0.2f, 0.5f, 1.0f), mass(1.0f), density(1.0f), 
          pressure(0.0f), isColliding(false) {}

    void update(float deltaTime) {
        // Add slight random turbulence
        static thread_local std::mt19937 rng(std::random_device{}());
        static thread_local std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
        float turbulence = 0.5f;
        acceleration.x += dist(rng) * turbulence;
        acceleration.y += gravity * deltaTime + dist(rng) * turbulence * 0.3f;
        acceleration.z += dist(rng) * turbulence;
        
        float speed = glm::length(velocity);
        if (speed > 0.001f) {
            glm::vec3 dragForce = -glm::normalize(velocity) * speed * speed * drag_coefficient;
            acceleration += dragForce;
        }
        
        velocity += acceleration * deltaTime;
        velocity *= dampingh;
        position += velocity * deltaTime;
        
        acceleration = glm::vec3(0.0f);
        isColliding = false;
        
        float margin = particle_radius;
        
        if (position.x <= -BOX_MID + margin) {
            position.x = -BOX_MID + margin;
            velocity.x = -velocity.x * elasticity;
            isColliding = true;
        }
        if (position.x >= BOX_MID - margin) {
            position.x = BOX_MID - margin;
            velocity.x = -velocity.x * elasticity;
            isColliding = true;
        }
        if (position.y <= -BOX_MID + margin) {
            position.y = -BOX_MID + margin;
            velocity.y = -velocity.y * elasticity;
            velocity.x *= 0.998f;
            velocity.z *= 0.998f;
            isColliding = true;
        }
        if (position.y >= BOX_MID - margin) {
            position.y = BOX_MID - margin;
            velocity.y = -velocity.y * elasticity;
            isColliding = true;
        }
        if (position.z <= -BOX_MID + margin) {
            position.z = -BOX_MID + margin;
            velocity.z = -velocity.z * elasticity;
            isColliding = true;
        }
        if (position.z >= BOX_MID - margin) {
            position.z = BOX_MID - margin;
            velocity.z = -velocity.z * elasticity;
            isColliding = true;
        }
    }

    void addForce(glm::vec3 force) {
        acceleration += force / mass;
    }
    
    void updateColor() {
        float speed = glm::length(velocity);
        float speedIntensity = std::min(speed / 5.0f, 1.0f);
        float collisionGlow = isColliding ? 0.5f : 0.0f;
        
        color.r = std::min(0.2f + speedIntensity * 0.3f + collisionGlow, 1.0f);
        color.g = std::min(0.4f + speedIntensity * 0.4f + collisionGlow * 0.4f, 1.0f);
        color.b = std::min(0.9f - speedIntensity * 0.2f, 1.0f);
    }
};
