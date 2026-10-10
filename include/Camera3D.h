#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <optional>


// Orbit camera for a 2D simulation drawn on the XY plane (Z is up).
// The camera orbits a `target` point on the ground; yaw/pitch/distance
// describe where it sits relative to that point.
//
// At yaw = 0 the camera sits at -Y looking toward +Y, so sim +X is screen-right
// and sim +Y is "into the screen" (up on the map when viewed from above).
class Camera3D
{
public:
    glm::vec3 target{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;                  // rotation around Z
    float pitch = glm::radians(50.0f); // angle above the ground plane
    float distance = 2.0f;

    float fovY = glm::radians(40.0f);
    float aspect = 16.0f / 9.0f;
    float zNear = 0.125f;
    float zFar = 150.0f;

    // --- limits ---
    float minDistance = 0.0625f;
    float maxDistance = 52.f;
    float minPitch = glm::radians(5.0f);
    float maxPitch = glm::radians(89.0f);

    // Optional world bounds for the target in X/Y (sim grid size).
    glm::vec2 boundsMin{-1e9f, -1e9f};
    glm::vec2 boundsMax{1e9f, 1e9f};

    // --- sensitivities ---
    float rotateSpeed = 0.005f; // radians per pixel
    float zoomFactor = 0.9f;    // distance multiplier per scroll notch

    void setViewport(int width, int height)
    {
        viewW = std::max(width, 1);
        viewH = std::max(height, 1);
        aspect = float(viewW) / float(viewH);
    }

    // --- matrices ---
    glm::vec3 position() const
    {
        float cp = std::cos(pitch), sp = std::sin(pitch);
        return target + distance * glm::vec3(cp * std::sin(yaw), -cp * std::cos(yaw), sp);
    }
    glm::mat4 view() const { return glm::lookAt(position(), target, glm::vec3(0, 0, 1)); }
    glm::mat4 proj() const { return glm::perspective(fovY, aspect, zNear, zFar); }
    glm::mat4 viewProj() const { return proj() * view(); }

    // --- input helpers (call from your window callbacks) ---

    // Mouse drag with e.g. right button: orbit.
    void rotate(float dxPixels, float dyPixels)
    {
        yaw -= dxPixels * rotateSpeed;
        pitch += dyPixels * rotateSpeed;
        pitch = std::clamp(pitch, minPitch, maxPitch);
    }

    // Mouse drag: pan so the ground follows the mouse.
    void pan(float dxPixels, float dyPixels)
    {
        float worldPerPixel = 2.0f * distance * std::tan(fovY * 0.5f) / float(viewH);
        target += (-dxPixels * groundRight() + dyPixels * groundForward()) * worldPerPixel;
        clampTarget();
    }

    // Scroll wheel. Positive = zoom in.
    void zoom(float scrollNotches)
    {
        distance *= std::pow(zoomFactor, scrollNotches);
        distance = std::clamp(distance, minDistance, maxDistance);
    }

    // Keyboard movement along the ground (WASD). Speed scales with zoom level.
    void moveGround(float right, float forward, float dt, float speed = 1.0f)
    {
        float s = speed * distance * dt;
        target += (groundRight() * right + groundForward() * forward) * s;
        clampTarget();
    }

    struct Ray
    {
        glm::vec3 origin, dir;
    };

    // mouse coordinates in window pixels, origin top-left (GLFW convention)
    Ray screenRay(float mouseX, float mouseY) const
    {
        float ndcX = 2.0f * mouseX / float(viewW) - 1.0f;
        float ndcY = 1.0f - 2.0f * mouseY / float(viewH);
        glm::mat4 inv = glm::inverse(viewProj());
        glm::vec4 n = inv * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
        glm::vec4 f = inv * glm::vec4(ndcX, ndcY, 1.0f, 1.0f);
        glm::vec3 p0 = glm::vec3(n) / n.w;
        glm::vec3 p1 = glm::vec3(f) / f.w;
        return {p0, glm::normalize(p1 - p0)};
    }

    // Intersect the mouse ray with the plane z = planeZ. Returns the world point,
    // or nullopt if the ray is parallel to / pointing away from the plane.
    std::optional<glm::vec3> groundHit(float mouseX, float mouseY, float planeZ = 0.0f) const
    {
        Ray r = screenRay(mouseX, mouseY);
        if (std::abs(r.dir.z) < 1e-6f)
            return std::nullopt;
        float t = (planeZ - r.origin.z) / r.dir.z;
        if (t < 0.0f)
            return std::nullopt;
        return r.origin + t * r.dir;
    }

    // Convenience: the sim cell under the mouse (sim x -> world X, sim y -> world Y).
    std::optional<glm::ivec2> cellAt(float mouseX, float mouseY, float planeZ = 0.0f) const
    {
        auto hit = groundHit(mouseX, mouseY, planeZ);
        if (!hit)
            return std::nullopt;
        return glm::ivec2(int(std::floor(hit->x)), int(std::floor(hit->y)));
    }

private:
    int viewW = 1280, viewH = 720;

    // Horizontal directions derived from yaw only, so panning stays on the ground
    // no matter the pitch.
    glm::vec3 groundForward() const { return glm::vec3(-std::sin(yaw), std::cos(yaw), 0.0f); }
    glm::vec3 groundRight() const { return glm::vec3(std::cos(yaw), std::sin(yaw), 0.0f); }

    void clampTarget()
    {
        target.x = std::clamp(target.x, boundsMin.x, boundsMax.x);
        target.y = std::clamp(target.y, boundsMin.y, boundsMax.y);
    }
};