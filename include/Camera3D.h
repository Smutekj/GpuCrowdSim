#pragma once

#include <cmath>
#include <optional>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>

class Camera3D
{
public:
    // Default: looking along +X, tilted 70 degrees down
    static glm::vec3 directionFromAngles(float yaw_deg, float pitch_deg)
    {
        const float yaw = glm::radians(yaw_deg);
        const float pitch = glm::radians(pitch_deg);
        return glm::vec3(std::cos(yaw) * std::cos(pitch),
                         std::sin(yaw) * std::cos(pitch),
                         std::sin(pitch));
    }

    Camera3D(const glm::vec3 &position = glm::vec3(0.0f),
             const glm::vec3 &direction = directionFromAngles(0.0f, -70.0f),
             float aspect_ratio = 16.0f / 9.0f,
             float fov = 45.0f,
             float near_plane = 0.1f,
             float far_plane = 4.0f)
        : m_pos(position),
          m_world_up(0.0f, 0.0f, 1.0f),
          m_fov(fov),
          m_aspect_ratio(aspect_ratio),
          m_near(near_plane),
          m_far(far_plane)
    {
        setDirection(direction);
    }

    float getNear() const { return m_near; }
    float getFar() const { return m_far; }

    glm::mat4 view() const
    {
        return glm::lookAt(m_pos, m_pos + m_direction, m_up);
    }

    glm::mat4 perspectiveProjection() const
    {
        return glm::perspective(glm::radians(m_fov), m_aspect_ratio, m_near, m_far);
    }

    glm::mat4 orthoProjection() const
    {
        const float h = m_ortho_height * 0.5f; // half height in world units
        const float w = h * m_aspect_ratio;    // half width
        return glm::ortho(-w, w, -h, h, m_near, m_far);
    }

    glm::mat4 viewProjection() const
    {
        return perspectiveProjection() * view();
    }

    glm::mat4 orthoView() const
    {
        return orthoProjection() * view();
    }

    // Number of world units visible vertically in ortho mode
    void setOrthoHeight(float height) { m_ortho_height = glm::max(height, 1e-3f); }
    float getOrthoHeight() const { return m_ortho_height; }

    // Pick the ortho height so objects at `distance` along the view direction
    // appear the same size as in the perspective view
    void matchOrthoToPerspective(float distance)
    {
        m_ortho_height = 2.0f * distance * std::tan(glm::radians(m_fov) * 0.5f);
    }

    void setPosition(const glm::vec3 &position) { m_pos = position; }
    void move(const glm::vec3 &offset) { m_pos += offset; }

    void rotate(float yaw_offset, float pitch_offset)
    {
        m_yaw += yaw_offset;
        m_pitch = glm::clamp(m_pitch + pitch_offset, -89.0f, 89.0f);
        updateVectors();
    }

    void setAspectRatio(float aspect_ratio) { m_aspect_ratio = aspect_ratio; }
    void setFov(float fov) { m_fov = glm::clamp(fov, 1.0f, 120.0f); }

    void setDirection(const glm::vec3 &direction)
    {
        if (glm::length(direction) < 1e-6f)
            return;

        glm::vec3 d = glm::normalize(direction);
        m_yaw = glm::degrees(std::atan2(d.y, d.x));
        m_pitch = glm::clamp(glm::degrees(std::asin(glm::clamp(d.z, -1.0f, 1.0f))), -89.0f, 89.0f);
        updateVectors();
    }

    void lookAt(const glm::vec3 &target_pos) { setDirection(target_pos - m_pos); }

    const glm::vec3 &position() const { return m_pos; }
    const glm::vec3 &getDirection() const { return m_direction; }
    const glm::vec3 &up() const { return m_up; }
    const glm::vec3 &getRight() const { return m_right; }

    struct Ray
    {
        glm::vec3 origin, dir;
    };

    // Call on window resize (pixels). Also updates the aspect ratio.
    void setViewport(int width, int height)
    {
        m_view_w = glm::max(width, 1);
        m_view_h = glm::max(height, 1);
        m_aspect_ratio = float(m_view_w) / float(m_view_h);
    }

    // Mouse in window pixels, origin top-left (GLFW convention).
    // use_ortho must match the projection you are rendering with.
    Ray screenRay(float mouse_x, float mouse_y, bool use_ortho = false) const
    {
        const float ndc_x = 2.0f * mouse_x / float(m_view_w) - 1.0f;
        const float ndc_y = 1.0f - 2.0f * mouse_y / float(m_view_h);

        const glm::mat4 proj = use_ortho ? orthoProjection() : perspectiveProjection();
        const glm::mat4 inv = glm::inverse(proj * view());

        const glm::vec4 n = inv * glm::vec4(ndc_x, ndc_y, -1.0f, 1.0f); // near plane
        const glm::vec4 f = inv * glm::vec4(ndc_x, ndc_y, 1.0f, 1.0f);  // far plane
        const glm::vec3 p0 = glm::vec3(n) / n.w;
        const glm::vec3 p1 = glm::vec3(f) / f.w;
        const glm::vec3 dir = glm::normalize(p1 - p0);

        // Perspective: all rays start at the eye. Ortho: rays are parallel, start at the near-plane point.
        return {use_ortho ? p0 : m_pos, dir};
    }

    // Intersect the mouse ray with the plane z = plane_z.
    // Returns nullopt if the ray is parallel to / pointing away from the plane.
    std::optional<glm::vec3> groundHit(float mouse_x, float mouse_y,
                                       bool use_ortho = false, float plane_z = 0.0f) const
    {
        const Ray r = screenRay(mouse_x, mouse_y, use_ortho);
        if (std::abs(r.dir.z) < 1e-6f)
            return std::nullopt;

        const float t = (plane_z - r.origin.z) / r.dir.z;
        if (t < 0.0f)
            return std::nullopt;

        return r.origin + t * r.dir;
    }

    void zoom(float factor, float ground_z = 0.0f)
    {
        factor = glm::max(factor, 1e-3f);

        m_ortho_height = glm::clamp(m_ortho_height / factor, m_min_ortho_height, m_max_ortho_height);

        const float d = distanceToGround(ground_z, m_max_zoom_distance);
        const float new_d = glm::clamp(d / factor, m_min_zoom_distance, m_max_zoom_distance);
        m_pos += m_direction * (d - new_d);
    }
    // Distance along the view ray to the ground plane (z = ground_z).
    // Falls back to `fallback` if the camera looks level/up or the plane is behind it.
    float distanceToGround(float ground_z = 0.0f, float fallback = 10.0f) const
    {
        if (m_direction.z > -1e-4f)
            return fallback;
        const float t = (ground_z - m_pos.z) / m_direction.z;
        return t > 0.0f ? t : fallback;
    }

    void setZoomLimits(float min_distance, float max_distance,
                       float min_ortho_height, float max_ortho_height)
    {
        m_min_zoom_distance = min_distance;
        m_max_zoom_distance = max_distance;
        m_min_ortho_height = min_ortho_height;
        m_max_ortho_height = max_ortho_height;
    }

    // Optional: lens zoom for perspective (changes FOV instead of moving the camera)
    void zoomFov(float factor) { setFov(m_fov / glm::max(factor, 1e-3f)); }

    // Same, but zooms toward the point on z = 0 under the cursor.
    // cursor_ndc: cursor in normalized device coords, x/y in [-1, 1], y up
    //   e.g. ndc = { 2*mx/width - 1, 1 - 2*my/height }
    // use_ortho: which projection is currently being rendered
    void zoomAt(float factor, const glm::vec2 &cursor_ndc, bool use_ortho, float ground_z = 0.0f)
    {
        glm::vec3 before;
        if (!unprojectToGround(cursor_ndc, use_ortho, ground_z, before))
        {
            zoom(factor, ground_z);
            return;
        }

        zoom(factor, ground_z);

        glm::vec3 after;
        if (unprojectToGround(cursor_ndc, use_ortho, ground_z, after))
            m_pos += before - after; // keep the same ground point under the cursor
    }

    bool unprojectToGround(const glm::vec2 &ndc, bool use_ortho, float ground_z, glm::vec3 &out) const
    {
        const glm::mat4 proj = use_ortho ? orthoProjection() : perspectiveProjection();
        const glm::mat4 inv = glm::inverse(proj * view());

        glm::vec4 n = inv * glm::vec4(ndc, -1.0f, 1.0f); // near plane point
        glm::vec4 f = inv * glm::vec4(ndc, 1.0f, 1.0f);  // far plane point
        const glm::vec3 a = glm::vec3(n) / n.w;
        const glm::vec3 dir = glm::vec3(f) / f.w - a;

        if (std::abs(dir.z) < 1e-6f)
            return false; // ray parallel to the ground

        const float t = (ground_z - a.z) / dir.z;
        if (t < 0.0f)
            return false; // ground is behind the ray start

        out = a + dir * t;
        return true;
    }

private:
    void updateVectors()
    {
        m_direction = glm::normalize(directionFromAngles(m_yaw, m_pitch));
        m_right = glm::normalize(glm::cross(m_direction, m_world_up));
        m_up = glm::normalize(glm::cross(m_right, m_direction));
    }

    glm::vec3 m_pos;
    glm::vec3 m_direction{1.0f, 0.0f, 0.0f};
    glm::vec3 m_up{0.0f, 0.0f, 1.0f};
    glm::vec3 m_right{0.0f, -1.0f, 0.0f};
    glm::vec3 m_world_up;

    float m_yaw = 0.0f;
    float m_pitch = 0.0f;

    float m_fov;
    float m_aspect_ratio;
    float m_near;
    float m_far;
    float m_ortho_height = 10.0f;

    float m_min_zoom_distance = 0.006f;
    float m_max_zoom_distance = 80.0f;
    float m_min_ortho_height = 2.0f;
    float m_max_ortho_height = 200.0f;

    int m_view_w = 1280;
    int m_view_h = 720;
};