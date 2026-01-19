// config.h - Global constants and configuration settings
#pragma once

// Window settings
const int window_width = 1920;
const int window_height = 1080;

// Simulation settings
const int particle_number = 3200;
const float gravity = -200.0f;           // Maximum gravity for fast flow
const float dampingh = 0.9999f;           // Minimal velocity decay
const float particle_size = 0.05f;
const float particle_radius = 0.07f;
const float elasticity = 1.0005f;       // Some bounce for splashing
const float collision_damp = 0.99f;   // Minimal energy loss
const float drag_coefficient = 0.01f;    // No air resistance

// Box bounds
const float box_size = 3.0f;
const float BOX_MID = box_size / 2.0f;

// Camera globals
extern float cameraAngleX;
extern float cameraAngleY;
extern float cameraDistance;
extern bool mousePressed;
extern double lastMouseX, lastMouseY;

// FPS globals
extern float currentFPS;
extern int frameCount;
extern float fpsTimer;

// Ray tracing settings
extern int rtMaxBounces;
extern bool rtEnableReflections;
extern bool rtEnableShadows;
extern float rtAmbientOcclusion;
