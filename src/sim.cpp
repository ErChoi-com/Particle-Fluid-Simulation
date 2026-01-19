// main2.cpp - Ray Traced Fluid Simulation
// Refactored main file - includes modular headers
// ============================================================================

#include <iostream>
#include <algorithm>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// Project headers
#include "config.h"
#include "shaders.h"
#include "raycasting.h"
#include "particle.h"
#include "fluid_simulation.h"
#include "renderer.h"

// ============================================================================
// GLOBAL VARIABLE DEFINITIONS
// ============================================================================

// Camera state
float cameraAngleX = 30.0f;
float cameraAngleY = 45.0f;
float cameraDistance = 8.0f;
bool mousePressed = false;
double lastMouseX = 0.0, lastMouseY = 0.0;

// FPS tracking
float currentFPS = 0.0f;
int frameCount = 0;
float fpsTimer = 0.0f;

// Ray tracing settings
int rtMaxBounces = 2;
bool rtEnableReflections = true;
bool rtEnableShadows = true;
float rtAmbientOcclusion = 0.5f;

// Ray casting state
RayMode currentRayMode = RayMode::NONE;
int selectedParticleIndex = -1;
glm::vec3 rayOrigin(0.0f);
glm::vec3 rayDirection(0.0f);
glm::vec3 lastHitPoint(0.0f);
bool rayActive = false;
float rayForceStrength = 50.0f;
float rayRadius = 0.5f;
bool showRayDebug = true;

// ============================================================================
// GLOBAL SIMULATION POINTER & CALLBACKS
// ============================================================================

FluidSimulation* fluidSim = nullptr;

void framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        mousePressed = (action == GLFW_PRESS);
        if (mousePressed) {
            glfwGetCursorPos(window, &lastMouseX, &lastMouseY);
            rayActive = (currentRayMode != RayMode::NONE);
        } else {
            rayActive = false;
            selectedParticleIndex = -1;
        }
    }
    if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS) {
        // Right-click cycles through ray modes
        int mode = static_cast<int>(currentRayMode);
        mode = (mode + 1) % 6;
        currentRayMode = static_cast<RayMode>(mode);
    }
}

void cursorPosCallback(GLFWwindow* window, double xpos, double ypos) {
    if (mousePressed && currentRayMode == RayMode::NONE) {
        // Camera rotation only in NONE mode
        cameraAngleY += (float)(xpos - lastMouseX) * 0.5f;
        cameraAngleX += (float)(ypos - lastMouseY) * 0.5f;
        cameraAngleX = glm::clamp(cameraAngleX, -89.0f, 89.0f);
        lastMouseX = xpos;
        lastMouseY = ypos;
    }
    // Always update mouse position for ray casting
    lastMouseX = xpos;
    lastMouseY = ypos;
}

void scrollCallback(GLFWwindow* window, double xoff, double yoff) {
    cameraDistance = glm::clamp(cameraDistance - (float)yoff * 0.5f, 3.0f, 20.0f);
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS) {
        switch (key) {
            case GLFW_KEY_1: currentRayMode = RayMode::NONE; break;
            case GLFW_KEY_2: currentRayMode = RayMode::SELECT; break;
            case GLFW_KEY_3: currentRayMode = RayMode::PUSH; break;
            case GLFW_KEY_4: currentRayMode = RayMode::PULL; break;
            case GLFW_KEY_5: currentRayMode = RayMode::EXPLODE; break;
            case GLFW_KEY_6: currentRayMode = RayMode::VORTEX; break;
            case GLFW_KEY_TAB:
                showRayDebug = !showRayDebug;
                break;
            case GLFW_KEY_UP:
                rayForceStrength = glm::min(rayForceStrength + 10.0f, 200.0f);
                break;
            case GLFW_KEY_DOWN:
                rayForceStrength = glm::max(rayForceStrength - 10.0f, 10.0f);
                break;
            case GLFW_KEY_LEFT:
                rayRadius = glm::max(rayRadius - 0.1f, 0.2f);
                break;
            case GLFW_KEY_RIGHT:
                rayRadius = glm::min(rayRadius + 0.1f, 2.0f);
                break;
            // Ray tracing controls
            case GLFW_KEY_F1:
                rtEnableReflections = !rtEnableReflections;
                std::cout << "Reflections: " << (rtEnableReflections ? "ON" : "OFF") << std::endl;
                break;
            case GLFW_KEY_F2:
                rtEnableShadows = !rtEnableShadows;
                std::cout << "Shadows: " << (rtEnableShadows ? "ON" : "OFF") << std::endl;
                break;
            case GLFW_KEY_F3:
                rtMaxBounces = std::max(0, rtMaxBounces - 1);
                std::cout << "Max bounces: " << rtMaxBounces << std::endl;
                break;
            case GLFW_KEY_F4:
                rtMaxBounces = std::min(5, rtMaxBounces + 1);
                std::cout << "Max bounces: " << rtMaxBounces << std::endl;
                break;
            case GLFW_KEY_F5:
                rtAmbientOcclusion = std::max(0.0f, rtAmbientOcclusion - 0.1f);
                std::cout << "Ambient Occlusion: " << rtAmbientOcclusion << std::endl;
                break;
            case GLFW_KEY_F6:
                rtAmbientOcclusion = std::min(1.0f, rtAmbientOcclusion + 0.1f);
                std::cout << "Ambient Occlusion: " << rtAmbientOcclusion << std::endl;
                break;
        }
    }
}

void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
    if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS && fluidSim)
        fluidSim->reset();
}

// ============================================================================
// MAIN FUNCTION
// ============================================================================

int main() {
    // Initialize GLFW
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }

    // Request OpenGL 3.3 Core Profile
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Create window
    GLFWwindow* window = glfwCreateWindow(window_width, window_height, 
        "Ray Traced Fluid - F1:Reflect F2:Shadow F3/F4:Bounces F5/F6:AO | 1-6:Modes R:Reset", NULL, NULL);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    // Load OpenGL functions with GLAD
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    std::cout << "OpenGL Version: " << glGetString(GL_VERSION) << std::endl;
    std::cout << "GLSL Version: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << std::endl;

    // Set callbacks
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetCursorPosCallback(window, cursorPosCallback);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetKeyCallback(window, keyCallback);

    // OpenGL settings
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.05f, 0.05f, 0.15f, 1.0f);

    // Initialize renderer and simulation
    Renderer renderer;
    renderer.init();

    fluidSim = new FluidSimulation();

    float lastTime = (float)glfwGetTime();

    // Main loop
    while (!glfwWindowShouldClose(window)) {
        // Calculate delta time
        float currentTime = (float)glfwGetTime();
        float deltaTime = std::min(currentTime - lastTime, 0.033f);
        lastTime = currentTime;

        // FPS calculation
        frameCount++;
        fpsTimer += deltaTime;
        if (fpsTimer >= 0.5f) {
            currentFPS = frameCount / fpsTimer;
            frameCount = 0;
            fpsTimer = 0.0f;
        }

        // Process input
        processInput(window);

        // Update simulation
        fluidSim->update(deltaTime);

        // Clear screen
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Calculate camera position and matrices
        float camX = cameraDistance * sin(glm::radians(cameraAngleY)) * cos(glm::radians(cameraAngleX));
        float camY = cameraDistance * sin(glm::radians(cameraAngleX));
        float camZ = cameraDistance * cos(glm::radians(cameraAngleY)) * cos(glm::radians(cameraAngleX));
        glm::vec3 camPos(camX, camY, camZ);

        glm::mat4 view = glm::lookAt(camPos, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)window_width / window_height, 0.1f, 100.0f);

        // ===== RAY CASTING LOGIC =====
        // Update ray from current mouse position
        screenToWorldRay(lastMouseX, lastMouseY, window_width, window_height,
                         view, projection, rayOrigin, rayDirection);
        
        // Apply ray forces when active
        if (rayActive && currentRayMode != RayMode::NONE) {
            switch (currentRayMode) {
                case RayMode::SELECT:
                    selectedParticleIndex = fluidSim->findClosestParticleToRay(rayOrigin, rayDirection, 100.0f);
                    if (selectedParticleIndex >= 0) {
                        // Calculate target position on ray plane
                        float tMin, tMax;
                        glm::vec3 boxMin(-BOX_MID), boxMax(BOX_MID);
                        if (rayBoxIntersect(rayOrigin, rayDirection, boxMin, boxMax, tMin, tMax)) {
                            glm::vec3 targetPos = rayOrigin + rayDirection * tMin;
                            fluidSim->dragParticle(selectedParticleIndex, targetPos, 10.0f);
                        }
                    }
                    break;
                case RayMode::PUSH:
                    fluidSim->applyPushForce(rayOrigin, rayDirection, rayForceStrength, rayRadius);
                    break;
                case RayMode::PULL:
                    fluidSim->applyPullForce(rayOrigin, rayDirection, rayForceStrength, rayRadius);
                    break;
                case RayMode::EXPLODE: {
                    // Apply explosion at ray-box intersection point
                    float tMin, tMax;
                    glm::vec3 boxMin(-BOX_MID), boxMax(BOX_MID);
                    if (rayBoxIntersect(rayOrigin, rayDirection, boxMin, boxMax, tMin, tMax)) {
                        glm::vec3 hitPoint = rayOrigin + rayDirection * tMin;
                        fluidSim->applyExplosionForce(hitPoint, rayForceStrength * 3.0f, rayRadius * 2.0f);
                    }
                    break;
                }
                case RayMode::VORTEX:
                    fluidSim->applyVortexForce(rayOrigin, rayDirection, rayForceStrength, rayRadius);
                    break;
                default:
                    break;
            }
        }
        
        // Calculate camera vectors for ray tracing
        glm::vec3 camTarget(0.0f);
        glm::vec3 camForward = glm::normalize(camTarget - camPos);
        glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
        glm::vec3 camRight = glm::normalize(glm::cross(camForward, worldUp));
        glm::vec3 camUp = glm::cross(camRight, camForward);
        
        // Render scene with RAY TRACING
        glDisable(GL_DEPTH_TEST);  // Ray tracing handles depth internally
        renderer.renderParticlesRayTraced(fluidSim->getParticles(), camPos, camRight, camUp, camForward, 45.0f);
        glEnable(GL_DEPTH_TEST);
        
        // Render ray visualization (if enabled and in ray mode) - overlay on ray traced image
        if (showRayDebug && currentRayMode != RayMode::NONE) {
            glClear(GL_DEPTH_BUFFER_BIT);  // Clear depth only so lines render on top
            renderer.renderRay(rayOrigin, rayDirection, 20.0f, view, projection, currentRayMode);
        }
        
        // Render 2D overlay (disable depth test)
        glDisable(GL_DEPTH_TEST);
        renderer.renderFPS((int)currentFPS);
        renderer.renderModeIndicator(currentRayMode);
        if (currentRayMode != RayMode::NONE) {
            renderer.renderCrosshair(lastMouseX, lastMouseY, currentRayMode);
        }
        glEnable(GL_DEPTH_TEST);

        // Swap buffers and poll events
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup
    renderer.cleanup();
    delete fluidSim;
    glfwTerminate();
    return 0;
}
