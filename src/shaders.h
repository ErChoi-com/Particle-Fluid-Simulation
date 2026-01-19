// shaders.h - GLSL shader source code
#pragma once

// Full-screen quad vertex shader for ray tracing
const char* raytracingVertexShader = R"(
#version 330 core
layout (location = 0) in vec2 aPos;

out vec2 TexCoords;

void main() {
    TexCoords = aPos * 0.5 + 0.5;  // Convert from [-1,1] to [0,1]
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

// Ray tracing fragment shader - the heart of the ray tracer
const char* raytracingFragmentShader = R"(
#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

// Camera uniforms
uniform vec3 camPos;
uniform vec3 camRight;
uniform vec3 camUp;
uniform vec3 camForward;
uniform float fov;
uniform float aspectRatio;

// Scene uniforms
uniform vec3 lightPos;
uniform vec3 lightColor;
uniform float boxHalf;
uniform int numParticles;
uniform float particleRadius;

// Particle data texture (position + color packed)
uniform samplerBuffer particleData;

// Ray tracing settings
uniform int maxBounces;
uniform float shadowSoftness;
uniform int enableReflections;
uniform int enableShadows;
uniform float ambientOcclusion;

const float EPSILON = 0.0001;
const float MAX_DIST = 100.0;
const float PI = 3.14159265359;

struct Ray {
    vec3 origin;
    vec3 direction;
};

struct HitInfo {
    bool hit;
    float t;
    vec3 point;
    vec3 normal;
    vec3 color;
    float reflectivity;
    int objectType;  // 0 = none, 1 = sphere, 2 = box wall
};

// Ray-sphere intersection
bool intersectSphere(Ray ray, vec3 center, float radius, out float t) {
    vec3 oc = ray.origin - center;
    float a = dot(ray.direction, ray.direction);
    float b = 2.0 * dot(oc, ray.direction);
    float c = dot(oc, oc) - radius * radius;
    float discriminant = b * b - 4.0 * a * c;
    
    if (discriminant < 0.0) return false;
    
    float sqrtD = sqrt(discriminant);
    float t1 = (-b - sqrtD) / (2.0 * a);
    float t2 = (-b + sqrtD) / (2.0 * a);
    
    if (t1 > EPSILON) { t = t1; return true; }
    if (t2 > EPSILON) { t = t2; return true; }
    return false;
}

// Ray-box intersection (interior walls)
bool intersectBox(Ray ray, vec3 boxMin, vec3 boxMax, out float t, out vec3 normal) {
    vec3 invDir = 1.0 / ray.direction;
    vec3 t1 = (boxMin - ray.origin) * invDir;
    vec3 t2 = (boxMax - ray.origin) * invDir;
    
    vec3 tmin = min(t1, t2);
    vec3 tmax = max(t1, t2);
    
    float tNear = max(max(tmin.x, tmin.y), tmin.z);
    float tFar = min(min(tmax.x, tmax.y), tmax.z);
    
    if (tFar < tNear || tFar < 0.0) return false;
    
    // We want the far intersection (inside the box looking out)
    t = tFar;
    if (t < EPSILON) return false;
    
    // Determine which face was hit
    vec3 hitPoint = ray.origin + ray.direction * t;
    vec3 center = (boxMin + boxMax) * 0.5;
    vec3 d = hitPoint - center;
    vec3 absD = abs(d);
    float halfSize = (boxMax.x - boxMin.x) * 0.5;
    
    if (absD.x > absD.y && absD.x > absD.z) {
        normal = vec3(-sign(d.x), 0.0, 0.0);
    } else if (absD.y > absD.z) {
        normal = vec3(0.0, -sign(d.y), 0.0);
    } else {
        normal = vec3(0.0, 0.0, -sign(d.z));
    }
    
    return true;
}

// Trace ray against all scene objects
HitInfo traceRay(Ray ray) {
    HitInfo hit;
    hit.hit = false;
    hit.t = MAX_DIST;
    hit.reflectivity = 0.0;
    hit.objectType = 0;
    
    // Test against all particles
    for (int i = 0; i < numParticles; i++) {
        // Fetch particle data from texture buffer
        vec4 posData = texelFetch(particleData, i * 2);
        vec4 colorData = texelFetch(particleData, i * 2 + 1);
        
        vec3 spherePos = posData.xyz;
        vec3 sphereColor = colorData.rgb;
        
        float t;
        if (intersectSphere(ray, spherePos, particleRadius, t)) {
            if (t < hit.t) {
                hit.hit = true;
                hit.t = t;
                hit.point = ray.origin + ray.direction * t;
                hit.normal = normalize(hit.point - spherePos);
                hit.color = sphereColor;
                hit.reflectivity = 0.3;  // Water-like reflectivity
                hit.objectType = 1;
            }
        }
    }
    
    // Test against box walls
    vec3 boxMin = vec3(-boxHalf);
    vec3 boxMax = vec3(boxHalf);
    float t;
    vec3 normal;
    if (intersectBox(ray, boxMin, boxMax, t, normal)) {
        if (t < hit.t) {
            hit.hit = true;
            hit.t = t;
            hit.point = ray.origin + ray.direction * t;
            hit.normal = normal;
            
            // Solid wall color with 2x2 wireframe grid
            vec3 p = hit.point;
            float lineWidth = 0.02;  // Thickness of wireframe lines
            
            // Determine which face was hit and create 2x2 grid wireframe
            float gridLine = 0.0;
            if (abs(normal.x) > 0.5) {
                // X face (left/right walls) - grid on YZ plane
                float gy = abs(p.y);  // Distance from center horizontal line
                float gz = abs(p.z);  // Distance from center vertical line
                if (gy < lineWidth || gz < lineWidth) gridLine = 1.0;
                // Outer border
                if (abs(p.y) > boxHalf - lineWidth || abs(p.z) > boxHalf - lineWidth) gridLine = 1.0;
            } else if (abs(normal.y) > 0.5) {
                // Y face (top/bottom walls) - grid on XZ plane
                float gx = abs(p.x);
                float gz = abs(p.z);
                if (gx < lineWidth || gz < lineWidth) gridLine = 1.0;
                // Outer border
                if (abs(p.x) > boxHalf - lineWidth || abs(p.z) > boxHalf - lineWidth) gridLine = 1.0;
            } else {
                // Z face (front/back walls) - grid on XY plane
                float gx = abs(p.x);
                float gy = abs(p.y);
                if (gx < lineWidth || gy < lineWidth) gridLine = 1.0;
                // Outer border
                if (abs(p.x) > boxHalf - lineWidth || abs(p.y) > boxHalf - lineWidth) gridLine = 1.0;
            }
            
            // Solid dark wall with bright wireframe
            vec3 wallColor = vec3(0.08, 0.08, 0.12);  // Dark solid wall
            vec3 wireColor = vec3(0.4, 0.4, 0.5);     // Brighter wireframe
            hit.color = mix(wallColor, wireColor, gridLine);
            hit.reflectivity = 0.05;
            hit.objectType = 2;
        }
    }
    
    return hit;
}

// Check if point is in shadow
float calcShadow(vec3 point, vec3 normal) {
    if (enableShadows == 0) return 1.0;
    
    vec3 toLight = lightPos - point;
    float lightDist = length(toLight);
    vec3 lightDir = toLight / lightDist;
    
    Ray shadowRay;
    shadowRay.origin = point + normal * EPSILON * 10.0;
    shadowRay.direction = lightDir;
    
    // Check for occlusion by particles
    float shadow = 1.0;
    for (int i = 0; i < numParticles; i++) {
        vec4 posData = texelFetch(particleData, i * 2);
        vec3 spherePos = posData.xyz;
        
        float t;
        if (intersectSphere(shadowRay, spherePos, particleRadius, t)) {
            if (t < lightDist) {
                // Soft shadow based on distance to occluder
                shadow *= 0.3;
            }
        }
    }
    
    return shadow;
}

// Calculate ambient occlusion
float calcAO(vec3 point, vec3 normal) {
    if (ambientOcclusion < 0.01) return 1.0;
    
    float ao = 1.0;
    float aoRadius = particleRadius * 4.0;
    
    for (int i = 0; i < numParticles; i++) {
        vec4 posData = texelFetch(particleData, i * 2);
        vec3 spherePos = posData.xyz;
        
        vec3 toSphere = spherePos - point;
        float dist = length(toSphere);
        
        if (dist < aoRadius && dist > particleRadius * 1.1) {
            float ndotl = max(0.0, dot(normal, normalize(toSphere)));
            float falloff = 1.0 - (dist / aoRadius);
            ao -= falloff * ndotl * ambientOcclusion * 0.1;
        }
    }
    
    return max(0.2, ao);
}

// Phong shading
vec3 shade(HitInfo hit, vec3 viewDir) {
    vec3 toLight = normalize(lightPos - hit.point);
    
    // Ambient
    float ao = calcAO(hit.point, hit.normal);
    vec3 ambient = hit.color * 0.15 * ao;
    
    // Diffuse
    float diff = max(dot(hit.normal, toLight), 0.0);
    vec3 diffuse = diff * hit.color * lightColor;
    
    // Specular (Blinn-Phong)
    vec3 halfDir = normalize(toLight + viewDir);
    float spec = pow(max(dot(hit.normal, halfDir), 0.0), 64.0);
    vec3 specular = spec * lightColor * 0.8;
    
    // Fresnel effect for water-like appearance
    float fresnel = pow(1.0 - max(dot(hit.normal, viewDir), 0.0), 3.0);
    specular *= (1.0 + fresnel * 2.0);
    
    // Shadow
    float shadow = calcShadow(hit.point, hit.normal);
    
    return ambient + (diffuse + specular) * shadow;
}

void main() {
    // Generate ray from camera through pixel
    vec2 uv = TexCoords * 2.0 - 1.0;
    uv.x *= aspectRatio;
    
    float fovScale = tan(fov * 0.5);
    vec3 rayDir = normalize(camForward + uv.x * camRight * fovScale + uv.y * camUp * fovScale);
    
    Ray ray;
    ray.origin = camPos;
    ray.direction = rayDir;
    
    vec3 finalColor = vec3(0.0);
    vec3 throughput = vec3(1.0);
    
    // Path tracing with reflections
    for (int bounce = 0; bounce <= maxBounces; bounce++) {
        HitInfo hit = traceRay(ray);
        
        if (!hit.hit) {
            // Sky gradient
            float t = 0.5 * (ray.direction.y + 1.0);
            vec3 skyColor = mix(vec3(0.1, 0.1, 0.15), vec3(0.02, 0.02, 0.05), t);
            finalColor += throughput * skyColor;
            break;
        }
        
        // Calculate shading
        vec3 viewDir = -ray.direction;
        vec3 color = shade(hit, viewDir);
        
        // Add color contribution
        finalColor += throughput * color * (1.0 - hit.reflectivity);
        
        // Handle reflections
        if (enableReflections == 1 && hit.reflectivity > 0.01 && bounce < maxBounces) {
            throughput *= hit.reflectivity;
            ray.origin = hit.point + hit.normal * EPSILON * 10.0;
            ray.direction = reflect(ray.direction, hit.normal);
        } else {
            break;
        }
    }
    
    // Tone mapping and gamma correction
    finalColor = finalColor / (finalColor + vec3(1.0));
    finalColor = pow(finalColor, vec3(1.0/2.2));
    
    FragColor = vec4(finalColor, 1.0);
}
)";

// Legacy particle vertex shader (for rasterization fallback)
const char* particleVertexShader = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aInstancePos;
layout (location = 3) in vec3 aInstanceColor;
layout (location = 4) in float aInstanceSize;

out vec3 FragPos;
out vec3 Normal;
out vec3 Color;

uniform mat4 view;
uniform mat4 projection;

void main() {
    vec3 scaledPos = aPos * aInstanceSize;
    vec3 worldPos = scaledPos + aInstancePos;
    FragPos = worldPos;
    Normal = aNormal;
    Color = aInstanceColor;
    gl_Position = projection * view * vec4(worldPos, 1.0);
}
)";

const char* particleFragmentShader = R"(
#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec3 Color;

uniform vec3 lightPos;
uniform vec3 viewPos;

void main() {
    float ambientStrength = 0.3;
    vec3 ambient = ambientStrength * vec3(1.0);
    
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * vec3(1.0);
    
    float specularStrength = 0.5;
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
    vec3 specular = specularStrength * spec * vec3(1.0);
    
    vec3 result = (ambient + diffuse + specular) * Color;
    FragColor = vec4(result, 1.0);
}
)";

const char* lineVertexShader = R"(
#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 view;
uniform mat4 projection;

void main() {
    gl_Position = projection * view * vec4(aPos, 1.0);
}
)";

const char* lineFragmentShader = R"(
#version 330 core
out vec4 FragColor;
uniform vec4 lineColor;

void main() {
    FragColor = lineColor;
}
)";

const char* textVertexShader = R"(
#version 330 core
layout (location = 0) in vec2 aPos;

uniform mat4 projection;

void main() {
    gl_Position = projection * vec4(aPos, 0.0, 1.0);
}
)";

const char* textFragmentShader = R"(
#version 330 core
out vec4 FragColor;
uniform vec3 textColor;

void main() {
    FragColor = vec4(textColor, 1.0);
}
)";

const char* rayVertexShader = R"(
#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 view;
uniform mat4 projection;

void main() {
    gl_Position = projection * view * vec4(aPos, 1.0);
}
)";

const char* rayFragmentShader = R"(
#version 330 core
out vec4 FragColor;
uniform vec4 rayColor;

void main() {
    FragColor = rayColor;
}
)";
