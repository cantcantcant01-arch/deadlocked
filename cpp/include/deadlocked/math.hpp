#pragma once

#include "deadlocked/shared.hpp"

#include <deque>
#include <functional>
#include <optional>
#include <utility>

namespace deadlocked::math {

inline constexpr std::size_t cylinder_samples = 64;

[[nodiscard]] Vec2 angles_from_vector(const Vec3& forward) noexcept;
[[nodiscard]] float angles_to_fov(const Vec2& view_angles, const Vec2& aim_angles) noexcept;
void clamp_angles(Vec2& angles) noexcept;

[[nodiscard]] std::optional<Vec2> world_to_screen(const Vec3& position, const Data& data) noexcept;
[[nodiscard]] Vec2 world_to_screen_normalized(const Vec3& position, const Data& data) noexcept;

[[nodiscard]] float compute_max_acceleration_component(
    const std::deque<Vec2>& history,
    const std::function<float(const Vec2&)>& component,
    float multiplier,
    std::pair<float, float> range,
    float fallback
);
[[nodiscard]] float soft_clamp_acceleration(float acceleration, float maximum, float decay_rate) noexcept;
void record_acceleration(std::deque<Vec2>& history, Vec2 value, std::size_t maximum_size);

[[nodiscard]] std::optional<float> ray_box_distance(
    Vec3 origin, Vec3 direction, Vec3 minimum, Vec3 maximum
) noexcept;
[[nodiscard]] std::optional<float> ray_sphere_distance(
    Vec3 origin, Vec3 direction, Vec3 center, float radius
) noexcept;
[[nodiscard]] std::optional<float> ray_capsule_distance(
    Vec3 origin, Vec3 direction, Vec3 start, Vec3 end, float radius
) noexcept;

} // namespace deadlocked::math
