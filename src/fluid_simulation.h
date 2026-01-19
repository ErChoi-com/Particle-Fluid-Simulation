// fluid_simulation.h - SPH Fluid Simulation Class
#pragma once

#include <vector>
#include <unordered_map>
#include <cmath>
#include <omp.h>
#include <glm/glm.hpp>
#include "config.h"
#include "particle.h"
#include "raycasting.h"

// ============================================================================
// FLUID SIMULATION CLASS
// ============================================================================

class FluidSimulation {
private:
    std::vector<Particle> particles;
    std::unordered_map<int, std::vector<int>> spatialHash;
    
    // SPH Water parameters - MAXIMUM FLOW RATE
    const float REST_DENSITY = 500.0f;    // Lower density = faster flow
    const float GAS_CONSTANT = 5000.0f;   // High pressure = fast spreading
    const float VISCOSITY = 10.0f;        // Very low viscosity = thin fluid
    const float H = 0.25f;                // Larger smoothing radius
    const float HSQ = H * H;
    const float COHESION = 5.0f;          // Low surface tension
    const float PRESSURE_MULT = 0.002f;   // Strong pressure forces
    
    float cellSize;
    int gridSizeX, gridSizeY, gridSizeZ;

    int hashPosition(float x, float y, float z) {
        int ix = (int)((x + BOX_MID) / cellSize);
        int iy = (int)((y + BOX_MID) / cellSize);
        int iz = (int)((z + BOX_MID) / cellSize);
        ix = std::max(0, std::min(ix, gridSizeX - 1));
        iy = std::max(0, std::min(iy, gridSizeY - 1));
        iz = std::max(0, std::min(iz, gridSizeZ - 1));
        return ix + iy * gridSizeX + iz * gridSizeX * gridSizeY;
    }

    void buildSpatialHash() {
        spatialHash.clear();
        for (int i = 0; i < (int)particles.size(); i++) {
            int hash = hashPosition(particles[i].position.x, particles[i].position.y, particles[i].position.z);
            spatialHash[hash].push_back(i);
        }
    }

    float poly6Kernel(float r) {
        if (r >= 0 && r <= H) {
            float x = (HSQ - r * r);
            return 315.0f / (65.0f * 3.14159265f * pow(H, 9)) * x * x * x;
        }
        return 0.0f;
    }

    float viscosityKernel(float r) {
        if (r >= 0 && r <= H) {
            return 45.0f / (3.14159265f * pow(H, 6)) * (H - r);
        }
        return 0.0f;
    }

public:
    FluidSimulation() {
        cellSize = H;
        gridSizeX = (int)ceil(box_size / cellSize) + 1;
        gridSizeY = (int)ceil(box_size / cellSize) + 1;
        gridSizeZ = (int)ceil(box_size / cellSize) + 1;
        
        omp_set_num_threads(omp_get_max_threads());
        
        float spacing = particle_radius * 1.8f;
        int particlesPerAxis = (int)cbrt(particle_number) + 1;
        
        float startX = -0.5f;
        float startY = -0.8f;
        float startZ = -0.5f;
        
        int count = 0;
        for (int x = 0; x < particlesPerAxis && count < particle_number; x++) {
            for (int y = 0; y < particlesPerAxis && count < particle_number; y++) {
                for (int z = 0; z < particlesPerAxis && count < particle_number; z++) {
                    particles.emplace_back(startX + x * spacing, startY + y * spacing, startZ + z * spacing);
                    count++;
                }
            }
        }
    }

    void update(float deltaTime) {
        int numParticles = (int)particles.size();
        buildSpatialHash();

        // Calculate density
        #pragma omp parallel for schedule(dynamic, 64)
        for (int i = 0; i < numParticles; i++) {
            Particle& p = particles[i];
            p.density = 0.0f;
            
            int ix = (int)((p.position.x + BOX_MID) / cellSize);
            int iy = (int)((p.position.y + BOX_MID) / cellSize);
            int iz = (int)((p.position.z + BOX_MID) / cellSize);
            ix = std::max(0, std::min(ix, gridSizeX - 1));
            iy = std::max(0, std::min(iy, gridSizeY - 1));
            iz = std::max(0, std::min(iz, gridSizeZ - 1));
            
            for (int dx = -1; dx <= 1; dx++) {
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dz = -1; dz <= 1; dz++) {
                        int nx = ix + dx, ny = iy + dy, nz = iz + dz;
                        if (nx >= 0 && nx < gridSizeX && ny >= 0 && ny < gridSizeY && nz >= 0 && nz < gridSizeZ) {
                            int hash = nx + ny * gridSizeX + nz * gridSizeX * gridSizeY;
                            auto it = spatialHash.find(hash);
                            if (it != spatialHash.end()) {
                                for (int j : it->second) {
                                    float dist = glm::distance(p.position, particles[j].position);
                                    if (dist < H) p.density += particles[j].mass * poly6Kernel(dist);
                                }
                            }
                        }
                    }
                }
            }
            p.pressure = GAS_CONSTANT * (p.density - REST_DENSITY);
        }

        // Calculate forces (pressure + viscosity + cohesion)
        std::vector<glm::vec3> forces(numParticles, glm::vec3(0.0f));
        
        #pragma omp parallel for schedule(dynamic, 64)
        for (int i = 0; i < numParticles; i++) {
            Particle& p = particles[i];
            glm::vec3 pressureForce(0.0f), viscosityForce(0.0f), cohesionForce(0.0f);
            
            int ix = (int)((p.position.x + BOX_MID) / cellSize);
            int iy = (int)((p.position.y + BOX_MID) / cellSize);
            int iz = (int)((p.position.z + BOX_MID) / cellSize);
            ix = std::max(0, std::min(ix, gridSizeX - 1));
            iy = std::max(0, std::min(iy, gridSizeY - 1));
            iz = std::max(0, std::min(iz, gridSizeZ - 1));
            
            for (int dx = -1; dx <= 1; dx++) {
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dz = -1; dz <= 1; dz++) {
                        int nx = ix + dx, ny = iy + dy, nz = iz + dz;
                        if (nx >= 0 && nx < gridSizeX && ny >= 0 && ny < gridSizeY && nz >= 0 && nz < gridSizeZ) {
                            int hash = nx + ny * gridSizeX + nz * gridSizeX * gridSizeY;
                            auto it = spatialHash.find(hash);
                            if (it != spatialHash.end()) {
                                for (int j : it->second) {
                                    if (i == j) continue;
                                    const Particle& n = particles[j];
                                    float dist = glm::distance(p.position, n.position);
                                    if (dist < H && dist > 0.0001f) {
                                        glm::vec3 dir = (n.position - p.position) / dist;
                                        
                                        // Pressure force (pushes particles apart when compressed)
                                        float pressureGrad = (p.pressure + n.pressure) / (2.0f * std::max(n.density, 0.001f));
                                        pressureForce -= dir * pressureGrad * PRESSURE_MULT * (H - dist) * (H - dist);
                                        
                                        // Viscosity force (smooths velocity differences)
                                        viscosityForce += (n.velocity - p.velocity) * viscosityKernel(dist) * n.mass / std::max(n.density, 0.001f) * VISCOSITY * 0.0001f;
                                        
                                        // Cohesion force (surface tension - pulls particles together)
                                        cohesionForce += dir * COHESION * (1.0f - dist / H) * n.mass * 0.001f;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            forces[i] = pressureForce + viscosityForce + cohesionForce;
        }

        #pragma omp parallel for
        for (int i = 0; i < numParticles; i++) {
            particles[i].addForce(forces[i]);
        }

        // Collisions
        #pragma omp parallel for schedule(dynamic, 64)
        for (int i = 0; i < numParticles; i++) {
            Particle& p = particles[i];
            int ix = (int)((p.position.x + BOX_MID) / cellSize);
            int iy = (int)((p.position.y + BOX_MID) / cellSize);
            int iz = (int)((p.position.z + BOX_MID) / cellSize);
            ix = std::max(0, std::min(ix, gridSizeX - 1));
            iy = std::max(0, std::min(iy, gridSizeY - 1));
            iz = std::max(0, std::min(iz, gridSizeZ - 1));
            
            for (int dx = -1; dx <= 1; dx++) {
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dz = -1; dz <= 1; dz++) {
                        int nx = ix + dx, ny = iy + dy, nz = iz + dz;
                        if (nx >= 0 && nx < gridSizeX && ny >= 0 && ny < gridSizeY && nz >= 0 && nz < gridSizeZ) {
                            int hash = nx + ny * gridSizeX + nz * gridSizeX * gridSizeY;
                            auto it = spatialHash.find(hash);
                            if (it != spatialHash.end()) {
                                for (int j : it->second) {
                                    if (j <= i) continue;
                                    glm::vec3 diff = p.position - particles[j].position;
                                    float distance = glm::length(diff);
                                    float minDist = particle_radius * 2.0f;
                                    
                                    if (distance < minDist && distance > 0.0001f) {
                                        glm::vec3 normal = diff / distance;
                                        float overlap = minDist - distance;
                                        
                                        #pragma omp critical
                                        {
                                            p.position += normal * (overlap * 0.5f);
                                            particles[j].position -= normal * (overlap * 0.5f);
                                            
                                            glm::vec3 relVel = p.velocity - particles[j].velocity;
                                            float velAlongNormal = glm::dot(relVel, normal);
                                            
                                            if (velAlongNormal < 0) {
                                                float impulse = -(1.0f + elasticity) * velAlongNormal;
                                                impulse /= (1.0f / p.mass + 1.0f / particles[j].mass);
                                                p.velocity += (impulse / p.mass) * normal;
                                                particles[j].velocity -= (impulse / particles[j].mass) * normal;
                                                p.velocity *= collision_damp;
                                                particles[j].velocity *= collision_damp;
                                            }
                                        }
                                        p.isColliding = true;
                                        particles[j].isColliding = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // Update particles
        #pragma omp parallel for
        for (int i = 0; i < numParticles; i++) {
            particles[i].update(deltaTime);
            particles[i].updateColor();
        }
    }

    const std::vector<Particle>& getParticles() const { return particles; }
    std::vector<Particle>& getParticlesMutable() { return particles; }
    
    // Find particle closest to ray
    int findClosestParticleToRay(const glm::vec3& rayOrig, const glm::vec3& rayDir, float maxDistance) {
        int closestIdx = -1;
        float closestDist = maxDistance;
        
        for (int i = 0; i < (int)particles.size(); i++) {
            float t;
            if (raySphereIntersect(rayOrig, rayDir, particles[i].position, particle_radius, t)) {
                if (t < closestDist) {
                    closestDist = t;
                    closestIdx = i;
                }
            }
        }
        return closestIdx;
    }
    
    // Apply push force - particles pushed away from ray
    void applyPushForce(const glm::vec3& rayOrig, const glm::vec3& rayDir, float strength, float radius) {
        #pragma omp parallel for
        for (int i = 0; i < (int)particles.size(); i++) {
            glm::vec3 closest = closestPointOnRay(rayOrig, rayDir, particles[i].position);
            glm::vec3 toParticle = particles[i].position - closest;
            float dist = glm::length(toParticle);
            
            if (dist < radius && dist > 0.001f) {
                float falloff = 1.0f - (dist / radius);
                falloff = falloff * falloff;  // Quadratic falloff
                glm::vec3 force = glm::normalize(toParticle) * strength * falloff;
                particles[i].addForce(force);
                particles[i].isColliding = true;  // Visual feedback
            }
        }
    }
    
    // Apply pull force - particles attracted toward ray
    void applyPullForce(const glm::vec3& rayOrig, const glm::vec3& rayDir, float strength, float radius) {
        #pragma omp parallel for
        for (int i = 0; i < (int)particles.size(); i++) {
            glm::vec3 closest = closestPointOnRay(rayOrig, rayDir, particles[i].position);
            glm::vec3 toRay = closest - particles[i].position;
            float dist = glm::length(toRay);
            
            if (dist < radius && dist > 0.001f) {
                float falloff = 1.0f - (dist / radius);
                glm::vec3 force = glm::normalize(toRay) * strength * falloff;
                particles[i].addForce(force);
                particles[i].isColliding = true;
            }
        }
    }
    
    // Apply explosion force from a point
    void applyExplosionForce(const glm::vec3& point, float strength, float radius) {
        #pragma omp parallel for
        for (int i = 0; i < (int)particles.size(); i++) {
            glm::vec3 toParticle = particles[i].position - point;
            float dist = glm::length(toParticle);
            
            if (dist < radius && dist > 0.001f) {
                float falloff = 1.0f - (dist / radius);
                falloff = falloff * falloff * falloff;  // Cubic falloff for explosive feel
                glm::vec3 force = glm::normalize(toParticle) * strength * falloff;
                particles[i].addForce(force);
                particles[i].isColliding = true;
            }
        }
    }
    
    // Apply vortex force - swirl particles around ray
    void applyVortexForce(const glm::vec3& rayOrig, const glm::vec3& rayDir, float strength, float radius) {
        #pragma omp parallel for
        for (int i = 0; i < (int)particles.size(); i++) {
            glm::vec3 closest = closestPointOnRay(rayOrig, rayDir, particles[i].position);
            glm::vec3 toParticle = particles[i].position - closest;
            float dist = glm::length(toParticle);
            
            if (dist < radius && dist > 0.001f) {
                float falloff = 1.0f - (dist / radius);
                // Cross product gives perpendicular (tangent) direction for swirl
                glm::vec3 tangent = glm::cross(rayDir, glm::normalize(toParticle));
                glm::vec3 force = tangent * strength * falloff;
                // Also add slight inward pull for tighter vortex
                force += glm::normalize(-toParticle) * strength * falloff * 0.3f;
                particles[i].addForce(force);
                particles[i].isColliding = true;
            }
        }
    }
    
    // Apply force to drag a single particle
    void dragParticle(int index, const glm::vec3& targetPos, float strength) {
        if (index >= 0 && index < (int)particles.size()) {
            glm::vec3 toTarget = targetPos - particles[index].position;
            particles[index].velocity = toTarget * strength;
            particles[index].isColliding = true;
        }
    }
    
    void reset() {
        particles.clear();
        float spacing = particle_radius * 1.8f;
        int particlesPerAxis = (int)cbrt(particle_number) + 1;
        float startX = -0.5f, startY = -0.8f, startZ = -0.5f;
        int count = 0;
        for (int x = 0; x < particlesPerAxis && count < particle_number; x++) {
            for (int y = 0; y < particlesPerAxis && count < particle_number; y++) {
                for (int z = 0; z < particlesPerAxis && count < particle_number; z++) {
                    particles.emplace_back(startX + x * spacing, startY + y * spacing, startZ + z * spacing);
                    count++;
                }
            }
        }
    }
};
