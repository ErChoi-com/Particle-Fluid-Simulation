// renderer.h - Modern OpenGL Renderer with Ray Tracing
#pragma once

#include <vector>
#include <iostream>
#include <cmath>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "config.h"
#include "shaders.h"
#include "particle.h"
#include "raycasting.h"

// ============================================================================
// RENDERER CLASS - Modern OpenGL with GLSL Shaders
// ============================================================================

class Renderer {
private:
    // Legacy rasterization buffers (kept for potential fallback)
    GLuint sphereVAO, sphereVBO, sphereEBO;
    GLuint instanceVBO;
    GLuint boxVAO, boxVBO;
    GLuint floorVAO, floorVBO;
    GLuint textVAO, textVBO;
    GLuint rayVAO, rayVBO;  // For ray visualization
    GLuint crosshairVAO, crosshairVBO;  // For crosshair/cursor
    
    // Ray tracing buffers
    GLuint fullscreenQuadVAO, fullscreenQuadVBO;
    GLuint particleTBO;      // Texture Buffer Object for particle data
    GLuint particleTexture;  // Texture to sample particle data in shader
    
    GLuint particleProgram;
    GLuint lineProgram;
    GLuint textProgram;
    GLuint rayProgram;
    GLuint raytracingProgram;  // Main ray tracing shader
    
    int sphereIndexCount;
    std::vector<float> sphereVertices;
    std::vector<unsigned int> sphereIndices;

    GLuint compileShader(const char* vertSrc, const char* fragSrc) {
        // Compile vertex shader
        GLuint vert = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vert, 1, &vertSrc, NULL);
        glCompileShader(vert);
        
        int success;
        char log[512];
        glGetShaderiv(vert, GL_COMPILE_STATUS, &success);
        if (!success) {
            glGetShaderInfoLog(vert, 512, NULL, log);
            std::cerr << "Vertex shader error: " << log << std::endl;
        }

        // Compile fragment shader
        GLuint frag = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(frag, 1, &fragSrc, NULL);
        glCompileShader(frag);
        
        glGetShaderiv(frag, GL_COMPILE_STATUS, &success);
        if (!success) {
            glGetShaderInfoLog(frag, 512, NULL, log);
            std::cerr << "Fragment shader error: " << log << std::endl;
        }

        // Link program
        GLuint program = glCreateProgram();
        glAttachShader(program, vert);
        glAttachShader(program, frag);
        glLinkProgram(program);
        
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success) {
            glGetProgramInfoLog(program, 512, NULL, log);
            std::cerr << "Shader link error: " << log << std::endl;
        }

        glDeleteShader(vert);
        glDeleteShader(frag);
        return program;
    }

    void generateSphere(int slices, int stacks) {
        sphereVertices.clear();
        sphereIndices.clear();
        
        for (int i = 0; i <= stacks; i++) {
            float phi = 3.14159265f * i / stacks;
            for (int j = 0; j <= slices; j++) {
                float theta = 2.0f * 3.14159265f * j / slices;
                
                float x = sin(phi) * cos(theta);
                float y = cos(phi);
                float z = sin(phi) * sin(theta);
                
                // Position
                sphereVertices.push_back(x);
                sphereVertices.push_back(y);
                sphereVertices.push_back(z);
                // Normal (same as position for unit sphere)
                sphereVertices.push_back(x);
                sphereVertices.push_back(y);
                sphereVertices.push_back(z);
            }
        }
        
        for (int i = 0; i < stacks; i++) {
            for (int j = 0; j < slices; j++) {
                int first = i * (slices + 1) + j;
                int second = first + slices + 1;
                
                sphereIndices.push_back(first);
                sphereIndices.push_back(second);
                sphereIndices.push_back(first + 1);
                
                sphereIndices.push_back(second);
                sphereIndices.push_back(second + 1);
                sphereIndices.push_back(first + 1);
            }
        }
        sphereIndexCount = sphereIndices.size();
    }

public:
    void init() {
        // Compile all shaders
        particleProgram = compileShader(particleVertexShader, particleFragmentShader);
        lineProgram = compileShader(lineVertexShader, lineFragmentShader);
        textProgram = compileShader(textVertexShader, textFragmentShader);
        rayProgram = compileShader(rayVertexShader, rayFragmentShader);
        raytracingProgram = compileShader(raytracingVertexShader, raytracingFragmentShader);

        // ===== Full-screen quad for ray tracing =====
        float quadVertices[] = {
            -1.0f, -1.0f,
             1.0f, -1.0f,
             1.0f,  1.0f,
            -1.0f, -1.0f,
             1.0f,  1.0f,
            -1.0f,  1.0f
        };
        
        glGenVertexArrays(1, &fullscreenQuadVAO);
        glGenBuffers(1, &fullscreenQuadVBO);
        glBindVertexArray(fullscreenQuadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, fullscreenQuadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // ===== Texture Buffer Object for particle data =====
        glGenBuffers(1, &particleTBO);
        glBindBuffer(GL_TEXTURE_BUFFER, particleTBO);
        glBufferData(GL_TEXTURE_BUFFER, particle_number * 8 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        
        glGenTextures(1, &particleTexture);
        glBindTexture(GL_TEXTURE_BUFFER, particleTexture);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, particleTBO);

        // Generate sphere mesh
        generateSphere(8, 8);

        // ===== Sphere VAO/VBO/EBO =====
        glGenVertexArrays(1, &sphereVAO);
        glGenBuffers(1, &sphereVBO);
        glGenBuffers(1, &sphereEBO);
        glGenBuffers(1, &instanceVBO);

        glBindVertexArray(sphereVAO);

        // Sphere vertex data
        glBindBuffer(GL_ARRAY_BUFFER, sphereVBO);
        glBufferData(GL_ARRAY_BUFFER, sphereVertices.size() * sizeof(float), sphereVertices.data(), GL_STATIC_DRAW);

        // Sphere index data
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphereEBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sphereIndices.size() * sizeof(unsigned int), sphereIndices.data(), GL_STATIC_DRAW);

        // Position attribute (location 0)
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        // Normal attribute (location 1)
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);

        // Instance buffer for per-particle data
        glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
        glBufferData(GL_ARRAY_BUFFER, particle_number * 7 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);

        // Instance position (location 2)
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(2);
        glVertexAttribDivisor(2, 1);  // Update per instance

        // Instance color (location 3)
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(3);
        glVertexAttribDivisor(3, 1);

        // Instance size (location 4)
        glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(4);
        glVertexAttribDivisor(4, 1);

        // ===== Box wireframe VAO =====
        float boxVertices[] = {
            // Bottom face
            -BOX_MID, -BOX_MID, -BOX_MID,  BOX_MID, -BOX_MID, -BOX_MID,
             BOX_MID, -BOX_MID, -BOX_MID,  BOX_MID, -BOX_MID,  BOX_MID,
             BOX_MID, -BOX_MID,  BOX_MID, -BOX_MID, -BOX_MID,  BOX_MID,
            -BOX_MID, -BOX_MID,  BOX_MID, -BOX_MID, -BOX_MID, -BOX_MID,
            // Top face
            -BOX_MID,  BOX_MID, -BOX_MID,  BOX_MID,  BOX_MID, -BOX_MID,
             BOX_MID,  BOX_MID, -BOX_MID,  BOX_MID,  BOX_MID,  BOX_MID,
             BOX_MID,  BOX_MID,  BOX_MID, -BOX_MID,  BOX_MID,  BOX_MID,
            -BOX_MID,  BOX_MID,  BOX_MID, -BOX_MID,  BOX_MID, -BOX_MID,
            // Vertical edges
            -BOX_MID, -BOX_MID, -BOX_MID, -BOX_MID,  BOX_MID, -BOX_MID,
             BOX_MID, -BOX_MID, -BOX_MID,  BOX_MID,  BOX_MID, -BOX_MID,
             BOX_MID, -BOX_MID,  BOX_MID,  BOX_MID,  BOX_MID,  BOX_MID,
            -BOX_MID, -BOX_MID,  BOX_MID, -BOX_MID,  BOX_MID,  BOX_MID,
        };

        glGenVertexArrays(1, &boxVAO);
        glGenBuffers(1, &boxVBO);
        glBindVertexArray(boxVAO);
        glBindBuffer(GL_ARRAY_BUFFER, boxVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(boxVertices), boxVertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // ===== Floor quad VAO =====
        float floorVertices[] = {
            -BOX_MID, -BOX_MID, -BOX_MID,
             BOX_MID, -BOX_MID, -BOX_MID,
             BOX_MID, -BOX_MID,  BOX_MID,
            -BOX_MID, -BOX_MID, -BOX_MID,
             BOX_MID, -BOX_MID,  BOX_MID,
            -BOX_MID, -BOX_MID,  BOX_MID,
        };

        glGenVertexArrays(1, &floorVAO);
        glGenBuffers(1, &floorVBO);
        glBindVertexArray(floorVAO);
        glBindBuffer(GL_ARRAY_BUFFER, floorVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(floorVertices), floorVertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // ===== Text VAO for FPS display =====
        glGenVertexArrays(1, &textVAO);
        glGenBuffers(1, &textVBO);
        glBindVertexArray(textVAO);
        glBindBuffer(GL_ARRAY_BUFFER, textVBO);
        glBufferData(GL_ARRAY_BUFFER, 2048 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // ===== Ray VAO for ray visualization =====
        glGenVertexArrays(1, &rayVAO);
        glGenBuffers(1, &rayVBO);
        glBindVertexArray(rayVAO);
        glBindBuffer(GL_ARRAY_BUFFER, rayVBO);
        glBufferData(GL_ARRAY_BUFFER, 6 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // ===== Crosshair VAO for 2D cursor =====
        glGenVertexArrays(1, &crosshairVAO);
        glGenBuffers(1, &crosshairVBO);
        glBindVertexArray(crosshairVAO);
        glBindBuffer(GL_ARRAY_BUFFER, crosshairVBO);
        glBufferData(GL_ARRAY_BUFFER, 256 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        glBindVertexArray(0);
    }

    // Ray traced rendering of particles
    void renderParticlesRayTraced(const std::vector<Particle>& particles, 
                                   const glm::vec3& camPos,
                                   const glm::vec3& camRight,
                                   const glm::vec3& camUp,
                                   const glm::vec3& camForward,
                                   float fov) {
        // Pack particle data into texture buffer (position + color)
        std::vector<float> particleData;
        particleData.reserve(particles.size() * 8);  // 4 floats pos, 4 floats color
        
        for (const auto& p : particles) {
            // Position + padding
            particleData.push_back(p.position.x);
            particleData.push_back(p.position.y);
            particleData.push_back(p.position.z);
            particleData.push_back(1.0f);  // padding
            // Color + padding
            particleData.push_back(p.color.r);
            particleData.push_back(p.color.g);
            particleData.push_back(p.color.b);
            particleData.push_back(1.0f);  // padding
        }
        
        // Upload particle data to GPU
        glBindBuffer(GL_TEXTURE_BUFFER, particleTBO);
        glBufferSubData(GL_TEXTURE_BUFFER, 0, particleData.size() * sizeof(float), particleData.data());
        
        // Bind ray tracing shader
        glUseProgram(raytracingProgram);
        
        // Set camera uniforms
        glUniform3fv(glGetUniformLocation(raytracingProgram, "camPos"), 1, glm::value_ptr(camPos));
        glUniform3fv(glGetUniformLocation(raytracingProgram, "camRight"), 1, glm::value_ptr(camRight));
        glUniform3fv(glGetUniformLocation(raytracingProgram, "camUp"), 1, glm::value_ptr(camUp));
        glUniform3fv(glGetUniformLocation(raytracingProgram, "camForward"), 1, glm::value_ptr(camForward));
        glUniform1f(glGetUniformLocation(raytracingProgram, "fov"), glm::radians(fov));
        glUniform1f(glGetUniformLocation(raytracingProgram, "aspectRatio"), (float)window_width / window_height);
        
        // Set scene uniforms
        glUniform3f(glGetUniformLocation(raytracingProgram, "lightPos"), 5.0f, 8.0f, 5.0f);
        glUniform3f(glGetUniformLocation(raytracingProgram, "lightColor"), 1.0f, 0.95f, 0.9f);
        glUniform1f(glGetUniformLocation(raytracingProgram, "boxHalf"), BOX_MID);
        glUniform1i(glGetUniformLocation(raytracingProgram, "numParticles"), (int)particles.size());
        glUniform1f(glGetUniformLocation(raytracingProgram, "particleRadius"), particle_radius);
        
        // Set ray tracing settings
        glUniform1i(glGetUniformLocation(raytracingProgram, "maxBounces"), rtMaxBounces);
        glUniform1i(glGetUniformLocation(raytracingProgram, "enableReflections"), rtEnableReflections ? 1 : 0);
        glUniform1i(glGetUniformLocation(raytracingProgram, "enableShadows"), rtEnableShadows ? 1 : 0);
        glUniform1f(glGetUniformLocation(raytracingProgram, "ambientOcclusion"), rtAmbientOcclusion);
        
        // Bind particle texture
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_BUFFER, particleTexture);
        glUniform1i(glGetUniformLocation(raytracingProgram, "particleData"), 0);
        
        // Draw full-screen quad
        glBindVertexArray(fullscreenQuadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    // Legacy rasterization render (for comparison/fallback)
    void renderParticles(const std::vector<Particle>& particles, const glm::mat4& view, const glm::mat4& projection, const glm::vec3& camPos) {
        // Build instance data array
        std::vector<float> instanceData;
        instanceData.reserve(particles.size() * 7);
        
        for (const auto& p : particles) {
            instanceData.push_back(p.position.x);
            instanceData.push_back(p.position.y);
            instanceData.push_back(p.position.z);
            instanceData.push_back(p.color.r);
            instanceData.push_back(p.color.g);
            instanceData.push_back(p.color.b);
            instanceData.push_back(particle_size);
        }

        // Upload instance data to GPU
        glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, instanceData.size() * sizeof(float), instanceData.data());

        // Use particle shader and set uniforms
        glUseProgram(particleProgram);
        glUniformMatrix4fv(glGetUniformLocation(particleProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(particleProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3f(glGetUniformLocation(particleProgram, "lightPos"), 5.0f, 10.0f, 5.0f);
        glUniform3fv(glGetUniformLocation(particleProgram, "viewPos"), 1, glm::value_ptr(camPos));

        // Draw all particles with a single instanced draw call
        glBindVertexArray(sphereVAO);
        glDrawElementsInstanced(GL_TRIANGLES, sphereIndexCount, GL_UNSIGNED_INT, 0, particles.size());
    }

    void renderBox(const glm::mat4& view, const glm::mat4& projection) {
        glUseProgram(lineProgram);
        glUniformMatrix4fv(glGetUniformLocation(lineProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(lineProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        
        // Draw wireframe box
        glUniform4f(glGetUniformLocation(lineProgram, "lineColor"), 0.5f, 0.5f, 0.5f, 1.0f);
        glBindVertexArray(boxVAO);
        glDrawArrays(GL_LINES, 0, 24);

        // Draw semi-transparent floor
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glUniform4f(glGetUniformLocation(lineProgram, "lineColor"), 0.3f, 0.3f, 0.4f, 0.3f);
        glBindVertexArray(floorVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void renderFPS(int fps) {
        glUseProgram(textProgram);
        glm::mat4 ortho = glm::ortho(0.0f, (float)window_width, 0.0f, (float)window_height);
        glUniformMatrix4fv(glGetUniformLocation(textProgram, "projection"), 1, GL_FALSE, glm::value_ptr(ortho));
        glUniform3f(glGetUniformLocation(textProgram, "textColor"), 0.0f, 1.0f, 0.3f);

        // Old-school bitmap font data
        const unsigned char fontData[10][7] = {
            {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},
            {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
            {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
            {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
            {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},
            {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
            {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},
            {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
            {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
            {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}
        };
        const unsigned char fontF[7] = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10};
        const unsigned char fontP[7] = {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10};
        const unsigned char fontS[7] = {0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E};
        const unsigned char fontColon[7] = {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00};

        std::vector<float> vertices;
        float scale = 3.0f;
        float charWidth = 6.0f * scale;
        float startX = window_width - 180;
        float startY = window_height - 30;

        auto drawChar = [&](const unsigned char* data, float x, float y) {
            for (int row = 0; row < 7; row++) {
                for (int col = 0; col < 5; col++) {
                    if (data[row] & (0x10 >> col)) {
                        float px = x + col * scale;
                        float py = y - row * scale;
                        float s = scale * 0.9f;
                        // Two triangles per pixel
                        vertices.insert(vertices.end(), {px, py, px+s, py, px+s, py-s, px, py, px+s, py-s, px, py-s});
                    }
                }
            }
        };

        // Draw "FPS:"
        drawChar(fontF, startX, startY);
        drawChar(fontP, startX + charWidth, startY);
        drawChar(fontS, startX + charWidth * 2, startY);
        drawChar(fontColon, startX + charWidth * 3, startY);

        // Draw FPS digits
        char fpsStr[8];
        snprintf(fpsStr, sizeof(fpsStr), "%d", std::min(fps, 999));
        float digitX = startX + charWidth * 4.5f;
        for (int i = 0; fpsStr[i]; i++) {
            int d = fpsStr[i] - '0';
            if (d >= 0 && d <= 9) {
                drawChar(fontData[d], digitX, startY);
                digitX += charWidth;
            }
        }

        glBindVertexArray(textVAO);
        glBindBuffer(GL_ARRAY_BUFFER, textVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());
        glDrawArrays(GL_TRIANGLES, 0, vertices.size() / 2);
    }

    void renderRay(const glm::vec3& origin, const glm::vec3& direction, float length,
                   const glm::mat4& view, const glm::mat4& projection, RayMode mode) {
        glm::vec3 endPoint = origin + direction * length;
        float rayVerts[] = {
            origin.x, origin.y, origin.z,
            endPoint.x, endPoint.y, endPoint.z
        };
        
        glBindBuffer(GL_ARRAY_BUFFER, rayVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(rayVerts), rayVerts);
        
        glUseProgram(rayProgram);
        glUniformMatrix4fv(glGetUniformLocation(rayProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(rayProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        
        // Color based on mode
        glm::vec4 color;
        switch (mode) {
            case RayMode::SELECT:  color = glm::vec4(1.0f, 1.0f, 0.0f, 1.0f); break;  // Yellow
            case RayMode::PUSH:    color = glm::vec4(1.0f, 0.3f, 0.3f, 1.0f); break;  // Red
            case RayMode::PULL:    color = glm::vec4(0.3f, 1.0f, 0.3f, 1.0f); break;  // Green
            case RayMode::EXPLODE: color = glm::vec4(1.0f, 0.5f, 0.0f, 1.0f); break;  // Orange
            case RayMode::VORTEX:  color = glm::vec4(0.8f, 0.3f, 1.0f, 1.0f); break;  // Purple
            default:               color = glm::vec4(0.5f, 0.5f, 0.5f, 1.0f); break;  // Gray
        }
        glUniform4fv(glGetUniformLocation(rayProgram, "rayColor"), 1, glm::value_ptr(color));
        
        glBindVertexArray(rayVAO);
        glLineWidth(2.0f);
        glDrawArrays(GL_LINES, 0, 2);
    }
    
    void renderCrosshair(double mouseX, double mouseY, RayMode mode) {
        float size = 15.0f;
        float cx = (float)mouseX;
        float cy = (float)(window_height - mouseY);  // Flip Y for OpenGL
        
        std::vector<float> verts;
        
        // Crosshair lines
        verts.insert(verts.end(), {cx - size, cy, cx + size, cy});  // Horizontal
        verts.insert(verts.end(), {cx, cy - size, cx, cy + size});  // Vertical
        
        // Circle for radius visualization (approximated with line segments)
        int segments = 32;
        float circleRadius = size * 0.8f;
        for (int i = 0; i < segments; i++) {
            float angle1 = 2.0f * 3.14159265f * i / segments;
            float angle2 = 2.0f * 3.14159265f * (i + 1) / segments;
            verts.push_back(cx + cos(angle1) * circleRadius);
            verts.push_back(cy + sin(angle1) * circleRadius);
            verts.push_back(cx + cos(angle2) * circleRadius);
            verts.push_back(cy + sin(angle2) * circleRadius);
        }
        
        glBindBuffer(GL_ARRAY_BUFFER, crosshairVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, verts.size() * sizeof(float), verts.data());
        
        glUseProgram(textProgram);
        glm::mat4 ortho = glm::ortho(0.0f, (float)window_width, 0.0f, (float)window_height);
        glUniformMatrix4fv(glGetUniformLocation(textProgram, "projection"), 1, GL_FALSE, glm::value_ptr(ortho));
        
        // Color based on mode
        glm::vec3 color;
        switch (mode) {
            case RayMode::SELECT:  color = glm::vec3(1.0f, 1.0f, 0.0f); break;
            case RayMode::PUSH:    color = glm::vec3(1.0f, 0.3f, 0.3f); break;
            case RayMode::PULL:    color = glm::vec3(0.3f, 1.0f, 0.3f); break;
            case RayMode::EXPLODE: color = glm::vec3(1.0f, 0.5f, 0.0f); break;
            case RayMode::VORTEX:  color = glm::vec3(0.8f, 0.3f, 1.0f); break;
            default:               color = glm::vec3(0.5f, 0.5f, 0.5f); break;
        }
        glUniform3fv(glGetUniformLocation(textProgram, "textColor"), 1, glm::value_ptr(color));
        
        glBindVertexArray(crosshairVAO);
        glDrawArrays(GL_LINES, 0, verts.size() / 2);
    }
    
    void renderModeIndicator(RayMode mode) {
        glUseProgram(textProgram);
        glm::mat4 ortho = glm::ortho(0.0f, (float)window_width, 0.0f, (float)window_height);
        glUniformMatrix4fv(glGetUniformLocation(textProgram, "projection"), 1, GL_FALSE, glm::value_ptr(ortho));
        
        // Simple bitmap font for mode indicator
        const unsigned char fontN[7] = {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11};
        const unsigned char fontO[7] = {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
        const unsigned char fontE[7] = {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F};
        const unsigned char fontS[7] = {0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E};
        const unsigned char fontL[7] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F};
        const unsigned char fontC[7] = {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E};
        const unsigned char fontT[7] = {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04};
        const unsigned char fontP[7] = {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10};
        const unsigned char fontU[7] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
        const unsigned char fontH[7] = {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};
        const unsigned char fontI[7] = {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E};
        const unsigned char fontX[7] = {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11};
        const unsigned char fontD[7] = {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C};
        const unsigned char fontV[7] = {0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04};
        const unsigned char fontR[7] = {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11};
        const unsigned char fontA[7] = {0x04, 0x0A, 0x11, 0x11, 0x1F, 0x11, 0x11};
        const unsigned char fontM[7] = {0x11, 0x1B, 0x15, 0x11, 0x11, 0x11, 0x11};
        
        std::vector<float> vertices;
        float scale = 2.5f;
        float charWidth = 6.0f * scale;
        float startX = 20;
        float startY = window_height - 30;
        
        auto drawChar = [&](const unsigned char* data, float x, float y) {
            for (int row = 0; row < 7; row++) {
                for (int col = 0; col < 5; col++) {
                    if (data[row] & (0x10 >> col)) {
                        float px = x + col * scale;
                        float py = y - row * scale;
                        float s = scale * 0.9f;
                        vertices.insert(vertices.end(), {px, py, px+s, py, px+s, py-s, px, py, px+s, py-s, px, py-s});
                    }
                }
            }
        };
        
        // Draw mode text
        const unsigned char* modeText[8];
        int modeLen = 0;
        glm::vec3 color;
        
        switch (mode) {
            case RayMode::NONE:
                modeText[0] = fontC; modeText[1] = fontA; modeText[2] = fontM;
                modeLen = 3; color = glm::vec3(0.5f, 0.5f, 0.5f);
                break;
            case RayMode::SELECT:
                modeText[0] = fontS; modeText[1] = fontE; modeText[2] = fontL;
                modeText[3] = fontE; modeText[4] = fontC; modeText[5] = fontT;
                modeLen = 6; color = glm::vec3(1.0f, 1.0f, 0.0f);
                break;
            case RayMode::PUSH:
                modeText[0] = fontP; modeText[1] = fontU; modeText[2] = fontS;
                modeText[3] = fontH;
                modeLen = 4; color = glm::vec3(1.0f, 0.3f, 0.3f);
                break;
            case RayMode::PULL:
                modeText[0] = fontP; modeText[1] = fontU; modeText[2] = fontL;
                modeText[3] = fontL;
                modeLen = 4; color = glm::vec3(0.3f, 1.0f, 0.3f);
                break;
            case RayMode::EXPLODE:
                modeText[0] = fontE; modeText[1] = fontX; modeText[2] = fontP;
                modeText[3] = fontL; modeText[4] = fontO; modeText[5] = fontD;
                modeText[6] = fontE;
                modeLen = 7; color = glm::vec3(1.0f, 0.5f, 0.0f);
                break;
            case RayMode::VORTEX:
                modeText[0] = fontV; modeText[1] = fontO; modeText[2] = fontR;
                modeText[3] = fontT; modeText[4] = fontE; modeText[5] = fontX;
                modeLen = 6; color = glm::vec3(0.8f, 0.3f, 1.0f);
                break;
        }
        
        glUniform3fv(glGetUniformLocation(textProgram, "textColor"), 1, glm::value_ptr(color));
        
        for (int i = 0; i < modeLen; i++) {
            drawChar(modeText[i], startX + i * charWidth, startY);
        }
        
        glBindVertexArray(textVAO);
        glBindBuffer(GL_ARRAY_BUFFER, textVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());
        glDrawArrays(GL_TRIANGLES, 0, vertices.size() / 2);
    }

    void cleanup() {
        glDeleteVertexArrays(1, &sphereVAO);
        glDeleteBuffers(1, &sphereVBO);
        glDeleteBuffers(1, &sphereEBO);
        glDeleteBuffers(1, &instanceVBO);
        glDeleteVertexArrays(1, &boxVAO);
        glDeleteBuffers(1, &boxVBO);
        glDeleteVertexArrays(1, &floorVAO);
        glDeleteBuffers(1, &floorVBO);
        glDeleteVertexArrays(1, &textVAO);
        glDeleteBuffers(1, &textVBO);
        glDeleteVertexArrays(1, &rayVAO);
        glDeleteBuffers(1, &rayVBO);
        glDeleteVertexArrays(1, &crosshairVAO);
        glDeleteBuffers(1, &crosshairVBO);
        glDeleteVertexArrays(1, &fullscreenQuadVAO);
        glDeleteBuffers(1, &fullscreenQuadVBO);
        glDeleteBuffers(1, &particleTBO);
        glDeleteTextures(1, &particleTexture);
        glDeleteProgram(particleProgram);
        glDeleteProgram(lineProgram);
        glDeleteProgram(textProgram);
        glDeleteProgram(rayProgram);
        glDeleteProgram(raytracingProgram);
    }
};
