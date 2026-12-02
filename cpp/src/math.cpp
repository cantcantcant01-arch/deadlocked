#include "deadlocked/math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace deadlocked::math {
namespace {

constexpr float pi = 3.14159265358979323846F;
constexpr float to_degrees = 180.0F / pi;

float wrap_degrees(const float value) noexcept {
    float wrapped = std::fmod(value + 180.0F, 360.0F);
    if (wrapped < 0.0F) wrapped += 360.0F;
    return wrapped - 180.0F;
}

float length(const Vec2 value) noexcept {
    return std::sqrt(value.x * value.x + value.y * value.y);
}

float dot(const Vec3 a, const Vec3 b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 subtract(const Vec3 a, const Vec3 b) noexcept {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 multiply(const Vec3 value, const float scalar) noexcept {
    return {value.x * scalar, value.y * scalar, value.z * scalar};
}

float length_squared(const Vec3 value) noexcept {
    return dot(value, value);
}

} // namespace

Vec2 angles_from_vector(const Vec3& forward) noexcept {
    const float yaw = std::atan2(forward.y, forward.x) * to_degrees;
    const float horizontal_length = std::sqrt(forward.x * forward.x + forward.y * forward.y);
    const float pitch = std::atan2(-forward.z, horizontal_length) * to_degrees;
    return {pitch, yaw};
}

float angles_to_fov(const Vec2& view_angles, const Vec2& aim_angles) noexcept {
    const Vec2 delta{view_angles.x - aim_angles.x, view_angles.y - aim_angles.y};
    return length({std::abs(wrap_degrees(delta.x)), std::abs(wrap_degrees(delta.y))});
}

void clamp_angles(Vec2& angles) noexcept {
    if (angles.x > 89.0F && angles.x <= 180.0F) angles.x = 89.0F;
    if (angles.x > 180.0F) angles.x -= 360.0F;
    if (angles.x < -89.0F) angles.x = -89.0F;
    angles.y = wrap_degrees(angles.y);
}

std::optional<Vec2> world_to_screen(const Vec3& position, const Data& data) noexcept {
    const auto& matrix = data.view_matrix.values;
    Vec2 screen{
        matrix[0] * position.x + matrix[1] * position.y + matrix[2] * position.z + matrix[3],
        matrix[4] * position.x + matrix[5] * position.y + matrix[6] * position.z + matrix[7]
    };
    const float w = matrix[12] * position.x + matrix[13] * position.y +
                    matrix[14] * position.z + matrix[15];

    if (w < 0.0001F) return std::nullopt;
    screen.x /= w;
    screen.y /= w;

    const Vec2 half{data.window_size.x * 0.5F, data.window_size.y * 0.5F};
    screen.x = half.x + 0.5F * screen.x * data.window_size.x + 0.5F;
    screen.y = half.y - 0.5F * screen.y * data.window_size.y + 0.5F;

    if (screen.x < 0.0F || screen.x > data.window_size.x ||
        screen.y < 0.0F || screen.y > data.window_size.y) {
        return std::nullopt;
    }
    return screen;
}

Vec2 world_to_screen_normalized(const Vec3& position, const Data& data) noexcept {
    const auto& matrix = data.view_matrix.values;
    Vec2 screen{
        matrix[0] * position.x + matrix[1] * position.y + matrix[2] * position.z + matrix[3],
        matrix[4] * position.x + matrix[5] * position.y + matrix[6] * position.z + matrix[7]
    };
    const float w = matrix[12] * position.x + matrix[13] * position.y +
                    matrix[14] * position.z + matrix[15];

    if (w > 0.0F) {
        screen.x /= w;
        screen.y /= w;
    }

    const Vec2 half{data.window_size.x * 0.5F, data.window_size.y * 0.5F};
    screen.x = half.x + 0.5F * screen.x * data.window_size.x + 0.5F;
    screen.y = half.y - 0.5F * screen.y * data.window_size.y + 0.5F;
    return screen;
}

float compute_max_acceleration_component(
    const std::deque<Vec2>& history,
    const std::function<float(const Vec2&)>& component,
    const float multiplier,
    const std::pair<float, float> range,
    const float fallback
) {
    if (history.size() < 3) return fallback;

    float sum = 0.0F;
    float weight_sum = 0.0F;
    for (std::size_t i = 0; i < history.size(); ++i) {
        const float weight = 1.0F + static_cast<float>(i) * 0.15F;
        sum += component(history[i]) * weight;
        weight_sum += weight;
    }
    if (weight_sum <= 0.0F) return fallback;
    return std::clamp((sum / weight_sum) * multiplier, range.first, range.second);
}

float soft_clamp_acceleration(
    const float acceleration,
    const float maximum,
    const float decay_rate
) noexcept {
    if (std::abs(acceleration) <= maximum) return acceleration;
    const float excess = std::abs(acceleration) - maximum;
    return std::copysign(maximum + excess * std::exp(-excess * decay_rate), acceleration);
}

void record_acceleration(
    std::deque<Vec2>& history,
    const Vec2 value,
    const std::size_t maximum_size
) {
    if (std::abs(value.x) >= 25.0F || std::abs(value.y) >= 25.0F || maximum_size == 0) return;
    history.push_front({std::abs(value.x), std::abs(value.y)});
    while (history.size() > maximum_size) history.pop_back();
}

std::optional<float> ray_box_distance(
    const Vec3 origin,
    const Vec3 direction,
    const Vec3 minimum,
    const Vec3 maximum
) noexcept {
    float near_distance = 0.0F;
    float far_distance = std::numeric_limits<float>::infinity();

    const std::array<float, 3> o{origin.x, origin.y, origin.z};
    const std::array<float, 3> d{direction.x, direction.y, direction.z};
    const std::array<float, 3> lo{minimum.x, minimum.y, minimum.z};
    const std::array<float, 3> hi{maximum.x, maximum.y, maximum.z};

    for (std::size_t axis = 0; axis < 3; ++axis) {
        if (std::abs(d[axis]) <= std::numeric_limits<float>::epsilon()) {
            if (o[axis] < lo[axis] || o[axis] > hi[axis]) return std::nullopt;
            continue;
        }

        float first = (lo[axis] - o[axis]) / d[axis];
        float second = (hi[axis] - o[axis]) / d[axis];
        if (first > second) std::swap(first, second);
        near_distance = std::max(near_distance, first);
        far_distance = std::min(far_distance, second);
        if (near_distance > far_distance) return std::nullopt;
    }

    if (far_distance < 0.0F) return std::nullopt;
    return std::max(near_distance, 0.0F);
}

std::optional<float> ray_sphere_distance(
    const Vec3 origin,
    const Vec3 direction,
    const Vec3 center,
    const float radius
) noexcept {
    const Vec3 offset = subtract(origin, center);
    const float projection = dot(offset, direction);
    const float discriminant = projection * projection -
        (length_squared(offset) - radius * radius);
    if (discriminant < 0.0F) return std::nullopt;

    const float root = std::sqrt(discriminant);
    const float near_distance = -projection - root;
    const float far_distance = -projection + root;
    if (near_distance >= 0.0F) return near_distance;
    if (far_distance >= 0.0F) return far_distance;
    return std::nullopt;
}

std::optional<float> ray_capsule_distance(
    const Vec3 origin,
    const Vec3 direction,
    const Vec3 start,
    const Vec3 end,
    const float radius
) noexcept {
    const Vec3 axis = subtract(end, start);
    const Vec3 offset = subtract(origin, start);
    const float axis_length_squared = length_squared(axis);
    const float axis_direction = dot(axis, direction);
    const float axis_offset = dot(axis, offset);
    const float direction_offset = dot(direction, offset);
    const float offset_length_squared = length_squared(offset);
    const float a = axis_length_squared - axis_direction * axis_direction;
    const float b = axis_length_squared * direction_offset - axis_offset * axis_direction;
    const float c = axis_length_squared * offset_length_squared -
        axis_offset * axis_offset - radius * radius * axis_length_squared;
    const float discriminant = b * b - a * c;

    std::optional<float> best;
    if (a > std::numeric_limits<float>::epsilon() && discriminant >= 0.0F) {
        const float distance = (-b - std::sqrt(discriminant)) / a;
        const float along_axis = axis_offset + distance * axis_direction;
        if (distance >= 0.0F && along_axis >= 0.0F &&
            along_axis <= axis_length_squared) {
            best = distance;
        }
    }

    const auto start_hit = ray_sphere_distance(origin, direction, start, radius);
    const auto end_hit = ray_sphere_distance(origin, direction, end, radius);
    if (start_hit && (!best || *start_hit < *best)) best = start_hit;
    if (end_hit && (!best || *end_hit < *best)) best = end_hit;
    return best;
}

} // namespace deadlocked::math
