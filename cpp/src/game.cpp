#include "deadlocked/game.hpp"

#if defined(_WIN32)

#include "deadlocked/constants.hpp"
#include "deadlocked/math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>
#include <deque>

namespace deadlocked::win32 {
namespace {

constexpr std::array<Bones, 19> player_bones{
    Bones::hip, Bones::spine1, Bones::spine2, Bones::spine3, Bones::spine4,
    Bones::neck, Bones::head,
    Bones::left_shoulder, Bones::left_elbow, Bones::left_hand,
    Bones::right_shoulder, Bones::right_elbow, Bones::right_hand,
    Bones::left_hip, Bones::left_knee, Bones::left_foot,
    Bones::right_hip, Bones::right_knee, Bones::right_foot
};

template <typename T>
T read_buffer_value(const std::vector<std::byte>& buffer, const std::size_t offset) {
    T value{};
    if (offset <= buffer.size() && sizeof(T) <= buffer.size() - offset) {
        std::memcpy(&value, buffer.data() + offset, sizeof(T));
    }
    return value;
}

} // namespace

std::int32_t BaseEntity::health(const GameReader& game) const {
    return game.process_.read<std::int32_t>(address_ + game.offsets_.entity.health);
}

std::int32_t BaseEntity::max_health(const GameReader& game) const {
    return game.process_.read<std::int32_t>(address_ + game.offsets_.entity.max_health);
}

Team BaseEntity::team(const GameReader& game) const {
    return team_from_u8(game.process_.read<std::uint8_t>(address_ + game.offsets_.entity.team))
        .value_or(Team::unassigned);
}

bool BaseEntity::alive(const GameReader& game) const {
    return game.process_.read<std::uint8_t>(address_ + game.offsets_.entity.life_state) == 0;
}

std::uintptr_t BaseEntity::game_scene_node(const GameReader& game) const {
    return game.process_.read<std::uintptr_t>(address_ + game.offsets_.entity.game_scene_node);
}

Vec3 BaseEntity::position(const GameReader& game) const {
    const auto node = game_scene_node(game);
    if (node == 0) return {};
    return game.process_.read<Vec3>(node + game.offsets_.game_scene_node.origin);
}

Vec3 BaseEntity::velocity(const GameReader& game) const {
    const auto address = address_ + game.offsets_.entity.velocity;
    const auto& offsets = game.offsets_.network_velocity;
    return {
        game.process_.read<float>(address + offsets.x),
        game.process_.read<float>(address + offsets.y),
        game.process_.read<float>(address + offsets.z)
    };
}

std::pair<Vec3, Vec3> BaseEntity::collision_bounds(const GameReader& game) const {
    const auto collision = game.process_.read<std::uintptr_t>(address_ + game.offsets_.entity.collision);
    if (collision == 0) return {};
    return {
        game.process_.read<Vec3>(collision + game.offsets_.collision.mins),
        game.process_.read<Vec3>(collision + game.offsets_.collision.maxs)
    };
}

Mat4 BaseEntity::collision_transform(const GameReader& game) const {
    const auto node = game_scene_node(game);
    if (node == 0) return Mat4::identity();

    const auto origin = position(game);
    const auto quaternion = game.process_.read<std::array<float, 4>>(
        node + game.offsets_.game_scene_node.node_to_world + 0x10
    );
    const std::array<float, 8> raw{
        origin.x, origin.y, origin.z, 0.0F,
        quaternion[0], quaternion[1], quaternion[2], quaternion[3]
    };
    return BoneTransform::from_memory(raw).matrix;
}

std::optional<std::uintptr_t> Player::client_entity(
    const GameReader& game, const std::size_t index
) {
    constexpr std::size_t maximum_entities = 64 * 512;
    if (index >= maximum_entities || game.offsets_.interface.entity == 0) {
        return std::nullopt;
    }

    const auto bucket_index = index >> 9;
    const auto index_in_bucket = index & 0x1FF;
    const auto bucket_address = game.offsets_.interface.entity +
        sizeof(std::uintptr_t) * bucket_index;
    const auto bucket = game.process_.try_read<std::uintptr_t>(bucket_address);
    if (!bucket || *bucket < 0x10000 || (*bucket >> 48U) != 0) {
        return std::nullopt;
    }

    const auto identity_size = game.offsets_.entity_identity.size;
    if (identity_size < 0x18 || identity_size > 0x1000 ||
        index_in_bucket > (std::numeric_limits<std::uintptr_t>::max() - *bucket) / identity_size) {
        return std::nullopt;
    }

    const auto identity = *bucket + identity_size * index_in_bucket;
    const auto entity = game.process_.try_read<std::uintptr_t>(identity);
    if (!entity || *entity == 0) return std::nullopt;
    return *entity;
}

std::optional<std::uintptr_t> Player::entity_from_handle(
    const GameReader& game, const std::int32_t handle
) {
    if (handle == 0 || handle == -1 || game.offsets_.entity_identity.size < 0x18) {
        return std::nullopt;
    }

    const auto raw_handle = static_cast<std::uint32_t>(handle);
    const auto index = static_cast<std::size_t>(raw_handle & 0x7FFFU);
    constexpr std::size_t maximum_entities = 64 * 512;
    if (index >= maximum_entities) return std::nullopt;

    const auto entity = client_entity(game, index);
    if (!entity) return std::nullopt;

    const auto bucket_index = index >> 9;
    const auto index_in_bucket = index & 0x1FF;
    const auto bucket_address = game.offsets_.interface.entity +
        sizeof(std::uintptr_t) * bucket_index;
    const auto bucket = game.process_.try_read<std::uintptr_t>(bucket_address);
    if (!bucket || *bucket < 0x10000 || (*bucket >> 48U) != 0) {
        return std::nullopt;
    }

    const auto identity_size = game.offsets_.entity_identity.size;
    if (index_in_bucket > (std::numeric_limits<std::uintptr_t>::max() - *bucket) /
            identity_size) {
        return std::nullopt;
    }

    const auto identity = *bucket + identity_size * index_in_bucket;
    const auto stored_handle = game.process_.try_read<std::uint32_t>(identity + 0x10);
    if (!stored_handle || *stored_handle != raw_handle) return std::nullopt;
    return entity;
}

std::optional<Player> Player::local(const GameReader& game) {
    const auto controller = game.process_.try_read<std::uintptr_t>(game.offsets_.direct.local_player);
    if (!controller || *controller == 0) return std::nullopt;
    return from_controller(*controller, game);
}

std::optional<Player> Player::from_controller(
    const std::uintptr_t controller, const GameReader& game
) {
    if (controller == 0) return std::nullopt;
    const auto handle = game.process_.try_read<std::int32_t>(
        controller + game.offsets_.controller.pawn
    );
    if (!handle) return std::nullopt;
    const auto pawn = entity_from_handle(game, *handle);
    if (!pawn) return std::nullopt;
    return Player(controller, *pawn);
}

bool Player::same_as(const Player& other) const noexcept {
    return controller_ == other.controller_ && pawn_.address() == other.pawn_.address();
}

std::int32_t Player::armor(const GameReader& game) const {
    return game.process_.read<std::int32_t>(pawn_.address() + game.offsets_.pawn.armor);
}

std::uint64_t Player::steam_id(const GameReader& game) const {
    return game.process_.read<std::uint64_t>(controller_ + game.offsets_.controller.steam_id);
}

std::int32_t Player::money(const GameReader& game) const {
    const auto services = game.process_.read<std::uintptr_t>(
        controller_ + game.offsets_.controller.money_services
    );
    if (services == 0) return 0;
    return game.process_.read<std::int32_t>(services + game.offsets_.controller.money);
}

std::string Player::name(const GameReader& game) const {
    return game.process_.read_string(controller_ + game.offsets_.controller.name);
}

std::optional<Player> Player::spectator_target(const GameReader& game) const {
    const auto services = game.process_.read<std::uintptr_t>(
        pawn_.address() + game.offsets_.pawn.observer_services
    );
    if (services == 0) return std::nullopt;

    const auto handle = game.process_.read<std::int32_t>(
        services + game.offsets_.observer_services.target
    );
    if (handle == -1) return std::nullopt;

    const auto target = entity_from_handle(game, handle);
    if (!target) return std::nullopt;
    return Player(0, *target);
}

bool Player::deathmatch_immunity(const GameReader& game) const {
    return game.process_.read<std::uint8_t>(
        pawn_.address() + game.offsets_.pawn.deathmatch_immunity
    ) != 0;
}

bool Player::scoped(const GameReader& game) const {
    return game.process_.read<std::uint8_t>(
        pawn_.address() + game.offsets_.pawn.is_scoped
    ) != 0;
}

std::int32_t Player::shots_fired(const GameReader& game) const {
    return game.process_.read<std::int32_t>(
        pawn_.address() + game.offsets_.pawn.shots_fired
    );
}

float Player::fov_multiplier(const GameReader& game) const {
    return game.process_.read<float>(
        pawn_.address() + game.offsets_.pawn.fov_multiplier
    );
}

WeaponClass Player::weapon_class(const GameReader& game) const {
    return deadlocked::weapon_class(weapon(game));
}

Vec2 Player::aim_punch(const GameReader& game) const {
    const auto services = game.process_.read<std::uintptr_t>(
        pawn_.address() + game.offsets_.pawn.aim_punch_services
    );
    if (services == 0) return {};

    const auto cache_offset = game.offsets_.aim_punch_services.aim_punch_cache;
    const auto length = game.process_.read<std::uintptr_t>(services + cache_offset);
    if (length == 0 || length > 4096) return {};

    const auto data_address = game.process_.read<std::uintptr_t>(services + cache_offset + 0x08);
    if (data_address == 0 || length - 1 > (std::numeric_limits<std::uintptr_t>::max() / 12)) {
        return {};
    }

    return game.process_.read<Vec2>(data_address + (length - 1) * 12);
}

std::optional<std::uintptr_t> Player::weapon_address(const GameReader& game) const {
    const auto services = game.process_.read<std::uintptr_t>(
        pawn_.address() + game.offsets_.pawn.weapon_services
    );
    if (services == 0) return std::nullopt;

    const auto handle = game.process_.try_read<std::int32_t>(
        services + game.offsets_.weapon_services.active_weapon
    );
    if (!handle) return std::nullopt;
    return entity_from_handle(game, *handle);
}

Weapon Player::weapon(const GameReader& game) const {
    const auto address = weapon_address(game);
    if (!address) return Weapon::none;
    const auto item_address = *address + game.offsets_.weapon.attribute_manager +
        game.offsets_.weapon.item + game.offsets_.econ_item_view.item_definition_index;
    return weapon_from_index(game.process_.read<std::uint16_t>(item_address));
}

std::int32_t Player::clip_ammo(const GameReader& game) const {
    const auto weapon_entity = weapon_address(game);
    if (!weapon_entity) return 0;
    return game.process_.read<std::int32_t>(*weapon_entity + game.offsets_.weapon.clip_primary);
}

std::int32_t Player::reserve_ammo(const GameReader& game) const {
    const auto weapon_entity = weapon_address(game);
    if (!weapon_entity) return 0;
    return game.process_.read<std::int32_t>(*weapon_entity + game.offsets_.weapon.reserve_ammo);
}

std::vector<Weapon> Player::all_weapons(const GameReader& game) const {
    std::vector<Weapon> result;
    const auto services = game.process_.read<std::uintptr_t>(
        pawn_.address() + game.offsets_.pawn.weapon_services
    );
    if (services == 0) return result;

    const auto length = game.process_.read<std::int32_t>(
        services + game.offsets_.weapon_services.weapons
    );
    if (length < 0 || length > 10) return result;

    const auto list = game.process_.read<std::uintptr_t>(
        services + game.offsets_.weapon_services.weapons + 0x08
    );
    if (list == 0) return result;

    for (std::int32_t i = 0; i < length; ++i) {
        const auto handle = game.process_.try_read<std::int32_t>(list + 0x04 * i);
        if (!handle) continue;
        const auto address = entity_from_handle(game, *handle);
        if (!address) continue;
        const auto item_address = *address + game.offsets_.weapon.attribute_manager +
            game.offsets_.weapon.item + game.offsets_.econ_item_view.item_definition_index;
        result.push_back(weapon_from_index(game.process_.read<std::uint16_t>(item_address)));
    }
    return result;
}

std::string Player::model_name(const GameReader& game) const {
    const auto node = pawn_.game_scene_node(game);
    if (node == 0) return {};
    const auto model_state = node + game.offsets_.game_scene_node.model_state;
    const auto name_address = game.process_.read<std::uintptr_t>(
        model_state + game.offsets_.game_scene_node.model_name
    );
    return name_address == 0 ? std::string{} : game.process_.read_string(name_address);
}

Vec3 Player::eye_position(const GameReader& game) const {
    const auto origin = pawn_.position(game);
    const auto offset = game.process_.read<Vec3>(
        pawn_.address() + game.offsets_.pawn.eye_offset
    );
    return {origin.x + offset.x, origin.y + offset.y, origin.z + offset.z};
}

Vec3 Player::bone_position(const GameReader& game, const std::size_t bone_index) const {
    const auto node = pawn_.game_scene_node(game);
    if (node == 0) return {};
    const auto bone_data = game.process_.read<std::uintptr_t>(
        node + game.offsets_.game_scene_node.model_state +
        game.offsets_.model_state.skeleton_instance
    );
    if (bone_data == 0 || bone_index > 0x1000) return {};
    return game.process_.read<Vec3>(bone_data + bone_index * 32);
}

std::int64_t Player::spotted_mask(const GameReader& game) const {
    return game.process_.read<std::int64_t>(
        pawn_.address() + game.offsets_.pawn.spotted_state + game.offsets_.spotted_state.mask
    );
}

std::pair<std::unordered_map<Bones, Vec3>, std::vector<BoneTransform>>
Player::skeleton_and_bones(const GameReader& game, const Player& local_player) const {
    std::unordered_map<Bones, Vec3> bones;
    const auto node = pawn_.game_scene_node(game);
    if (node == 0) return {std::move(bones), {}};

    const auto bone_data = game.process_.read<std::uintptr_t>(
        node + game.offsets_.game_scene_node.model_state +
        game.offsets_.model_state.skeleton_instance
    );
    if (bone_data == 0) return {std::move(bones), {}};

    const auto raw_bones = game.process_.read_typed_vector<std::array<float, 8>>(
        bone_data, 32, cs2::mesh_skeleton_bone_count
    );
    if (raw_bones.size() < cs2::mesh_skeleton_bone_count) return {std::move(bones), {}};

    std::vector<BoneTransform> skeleton;
    skeleton.reserve(raw_bones.size());
    for (const auto& raw : raw_bones) skeleton.push_back(BoneTransform::from_memory(raw));

    for (const auto bone : player_bones) {
        const auto index = static_cast<std::size_t>(bone);
        if (index < skeleton.size()) bones.emplace(bone, skeleton[index].position);
    }

    const auto mask = spotted_mask(game);
    const auto local_index = game.local_pawn_index_;
    const bool spotted = local_index < 64 &&
        (static_cast<std::uint64_t>(mask) & (std::uint64_t{1} << local_index)) != 0;
    const auto eye = local_player.eye_position(game);
    (void)eye;

    for (auto& bone : skeleton) bone.visibility = spotted ? 1.0F : 0.0F;
    return {std::move(bones), std::move(skeleton)};
}

bool Player::dormant(const GameReader& game) const {
    const auto node = pawn_.game_scene_node(game);
    if (node == 0) return true;
    return game.process_.read<std::uint8_t>(node + game.offsets_.game_scene_node.dormant) != 0;
}

bool Player::valid(const GameReader& game) const {
    return !dormant(game) && pawn_.health(game) > 0 &&
        pawn_.alive(game) && !deathmatch_immunity(game);
}

bool Player::flashed(const GameReader& game) const {
    return game.process_.read<float>(
        pawn_.address() + game.offsets_.pawn.flash_duration
    ) > 0.2F;
}

std::int32_t Player::color(const GameReader& game) const {
    return game.process_.read<std::int32_t>(controller_ + game.offsets_.controller.color);
}

float Player::rotation(const GameReader& game) const {
    return game.process_.read<float>(
        pawn_.address() + game.offsets_.pawn.eye_angles + 0x04
    );
}

Vec2 Player::view_angles(const GameReader& game) const {
    return game.process_.read<Vec2>(pawn_.address() + game.offsets_.pawn.view_angles);
}

bool Player::has_defuser(const GameReader& game) const {
    const auto services = game.process_.read<std::uintptr_t>(
        pawn_.address() + game.offsets_.pawn.item_services
    );
    return services != 0 && game.process_.read<std::uint8_t>(
        services + game.offsets_.item_services.has_defuser
    ) != 0;
}

bool Player::has_helmet(const GameReader& game) const {
    const auto services = game.process_.read<std::uintptr_t>(
        pawn_.address() + game.offsets_.pawn.item_services
    );
    return services != 0 && game.process_.read<std::uint8_t>(
        services + game.offsets_.item_services.has_helmet
    ) != 0;
}

bool Player::has_bomb(const GameReader& game) const {
    const auto weapons = all_weapons(game);
    return std::find(weapons.begin(), weapons.end(), Weapon::c4) != weapons.end();
}

std::optional<std::int32_t> Player::round_kills(const GameReader& game) const {
    const auto services = game.process_.read<std::uintptr_t>(
        controller_ + game.offsets_.controller.action_tracking_services
    );
    if (services == 0) return std::nullopt;
    return game.process_.read<std::int32_t>(
        services + game.offsets_.action_tracking.round_kills
    );
}

std::optional<std::int32_t> Player::total_hits(const GameReader& game) const {
    const auto services = game.process_.read<std::uintptr_t>(
        pawn_.address() + game.offsets_.pawn.bullet_services
    );
    if (services == 0) return std::nullopt;
    return game.process_.read<std::int32_t>(
        services + game.offsets_.bullet_services.total_hits
    );
}

bool Player::visible(const GameReader& game, const Player& local_player) const {
    const auto mask = static_cast<std::uint64_t>(spotted_mask(game));
    const auto index = game.local_pawn_index_;
    if (index >= 64) return false;
    const bool spotted = (mask & (std::uint64_t{1} << index)) != 0;
    (void)local_player;
    return spotted;
}

bool Player::in_air(const GameReader& game) const {
    const auto flags = game.process_.read<std::int32_t>(
        pawn_.address() + game.offsets_.pawn.flags
    );
    return (flags & 1) == 0;
}

std::optional<SoundType> Player::sound(const GameReader& game) const {
    const auto shots_fired = game.process_.read<std::int32_t>(
        pawn_.address() + game.offsets_.pawn.shots_fired
    );
    if (shots_fired > 0) return SoundType::gunshot;

    const auto velocity = pawn_.velocity(game);
    const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
    const auto current_weapon = weapon(game);
    const bool jumping = velocity.z > 100.0F && in_air(game);
    const bool walking = speed > 100.0F;
    const bool standing = speed < 10.0F;
    const bool is_scoped = scoped(game);

    if (walking || standing) return std::nullopt;
    if (is_scoped && deadlocked::weapon_class(current_weapon) == WeaponClass::sniper) {
        return SoundType::weapon;
    }
    if (speed > 150.0F || jumping || velocity.z < -200.0F) return SoundType::footstep;
    return std::nullopt;
}

PlayerData Player::make_data(
    const GameReader& game, const Player& local_player, const bool local_view
) const {
    PlayerData result;
    result.steam_id = steam_id(game);
    result.money = money(game);
    result.team = pawn_.team(game);
    result.health = pawn_.health(game);
    result.max_health = pawn_.max_health(game);
    result.armor = armor(game);
    result.position = pawn_.position(game);
    result.head = bone_position(game, static_cast<std::size_t>(Bones::head));
    result.name = name(game);
    result.model_name = model_name(game);
    result.weapon = weapon(game);
    result.ammo = {clip_ammo(game), reserve_ammo(game)};
    auto [bone_map, skeleton_data] = skeleton_and_bones(game, local_player);
    result.bones = std::move(bone_map);
    result.skeleton = std::move(skeleton_data);
    result.has_defuser = has_defuser(game);
    result.has_helmet = has_helmet(game);
    result.has_bomb = has_bomb(game);
    result.visible = local_view || visible(game, local_player);
    result.color = color(game);
    result.rotation = rotation(game);
    result.sound = local_view ? std::nullopt : sound(game);
    const auto [mins, maxs] = pawn_.collision_bounds(game);
    result.collision_mins = mins;
    result.collision_maxs = maxs;
    result.collision_transform = pawn_.collision_transform(game);
    return result;
}

bool GameReader::setup() {
    is_valid_ = false;
    memory_error_.clear();
    process_ = Process{};

    auto process = Process::open(cs2::process_name, false);
    if (!process) {
        memory_error_ = L"CS2 is not running.";
        return false;
    }

    process_ = std::move(*process);
    memory_error_ = process_.error();
    if (!process_.valid()) {
        if (memory_error_.empty()) {
            memory_error_ = L"Windows could not open the CS2 process for reading.";
        }
        process_ = Process{};
        return false;
    }

    const auto offsets = Offsets::find(process_);
    if (!offsets) {
        memory_error_ =
            L"Could not resolve CS2 modules, signatures, interfaces, or schema fields. "
            L"They may have changed in a game update.";
        process_ = Process{};
        return false;
    }

    if (offsets->interface.entity < 0x10000 ||
        (offsets->interface.entity >> 48U) != 0 ||
        offsets->direct.local_player < 0x10000 ||
        (offsets->direct.local_player >> 48U) != 0 ||
        offsets->entity_identity.size < 0x18 || offsets->entity_identity.size > 0x1000) {
        memory_error_ = L"CS2 returned incomplete or invalid entity-list offsets.";
        process_ = Process{};
        return false;
    }

    offsets_ = *offsets;
    last_cache_ = std::chrono::steady_clock::time_point{};
    previous_hits_.reset();
    previous_kills_.reset();
    is_valid_ = true;
    return true;
}

bool GameReader::valid() const {
    return is_valid_ && process_.valid();
}

void GameReader::cache_entities() {
    players_.clear();
    dead_players_.clear();
    entities_.clear();
    planted_c4_.reset();

    const auto local = Player::local(*this);
    if (!local) return;

    const auto handle = process_.try_read<std::int32_t>(
        local->controller() + offsets_.controller.pawn
    );
    if (!handle) return;

    local_pawn_index_ = static_cast<std::size_t>(
        static_cast<std::uint32_t>(*handle) & 0x7FFFU
    );
    if (local_pawn_index_ > 0) --local_pawn_index_;

    constexpr std::size_t bucket_count = 64;
    const auto bucket_bytes = process_.read_bytes(
        offsets_.interface.entity, sizeof(std::uintptr_t) * bucket_count
    );
    if (bucket_bytes.size() != sizeof(std::uintptr_t) * bucket_count) return;

    for (std::size_t bucket = 0; bucket < bucket_count; ++bucket) {
        const auto bucket_pointer = read_buffer_value<std::uintptr_t>(
            bucket_bytes, bucket * sizeof(std::uintptr_t)
        );
        get_entities_in_bucket(bucket, bucket_pointer, *local);
    }
}

void GameReader::get_entities_in_bucket(
    const std::size_t bucket_index,
    const std::uintptr_t bucket_pointer,
    const Player& local_player
) {
    if (bucket_index >= 64 || bucket_pointer < 0x10000 ||
        (bucket_pointer >> 48U) != 0) {
        return;
    }

    const auto identity_size = offsets_.entity_identity.size;
    if (identity_size < 0x18 || identity_size > 0x1000) return;

    constexpr std::size_t identities_per_bucket = 512;
    const auto bucket_size = identities_per_bucket * identity_size;
    const auto bucket = process_.read_bytes(bucket_pointer, bucket_size);
    if (bucket.size() != bucket_size) return;

    for (std::size_t index_in_bucket = 0; index_in_bucket < identities_per_bucket; ++index_in_bucket) {
        const auto identity_offset = index_in_bucket * identity_size;
        const auto entity = read_buffer_value<std::uintptr_t>(bucket, identity_offset);
        if (entity < 0x10000 || (entity >> 48U) != 0) continue;

        const auto handle = read_buffer_value<std::uint32_t>(bucket, identity_offset + 0x10);
        const auto handle_index = handle & 0x7FFFU;
        const auto entity_index = static_cast<std::uint32_t>(
            bucket_index * identities_per_bucket + index_in_bucket
        );
        if (entity_index != handle_index) continue;

        const auto vtable = process_.try_read<std::uintptr_t>(entity);
        if (!vtable || *vtable < 0x10000 || (*vtable >> 48U) != 0) continue;
        const auto rtti = process_.try_read<std::uintptr_t>(*vtable - 0x08);
        if (!rtti || *rtti < 0x10000 || (*rtti >> 48U) != 0) continue;
        const auto name_pointer = process_.try_read<std::uintptr_t>(*rtti + 0x08);
        if (!name_pointer || *name_pointer < 0x10000 || (*name_pointer >> 48U) != 0) continue;
        const auto class_name = process_.read_string(*name_pointer);
        if (class_name.empty()) continue;

        if (class_name == cs2::class_names::player_controller) {
            auto player = Player::from_controller(entity, *this);
            if (!player) continue;
            if (!player->valid(*this)) {
                dead_players_.push_back(*player);
                continue;
            }
            if (player->same_as(local_player)) continue;
            players_.push_back(*player);
        } else if (class_name == cs2::class_names::planted_c4) {
            BaseEntity bomb(entity);
            const bool exploded = process_.read<std::uint8_t>(
                entity + offsets_.planted_c4.has_exploded
            ) != 0;
            const bool defused = process_.read<std::uint8_t>(
                entity + offsets_.planted_c4.is_defused
            ) != 0;
            if (!exploded && !defused) planted_c4_ = bomb;
        } else if (class_name == cs2::class_names::inferno) {
            entities_.push_back({CachedEntity::Kind::inferno, entity, Weapon::none});
        } else if (class_name == cs2::class_names::smoke) {
            entities_.push_back({CachedEntity::Kind::smoke, entity, Weapon::none});
        } else if (class_name == cs2::class_names::molotov) {
            entities_.push_back({CachedEntity::Kind::molotov, entity, Weapon::none});
        } else if (class_name == cs2::class_names::flashbang) {
            entities_.push_back({CachedEntity::Kind::flashbang, entity, Weapon::none});
        } else if (class_name == cs2::class_names::he_grenade) {
            entities_.push_back({CachedEntity::Kind::he_grenade, entity, Weapon::none});
        } else if (class_name == cs2::class_names::decoy) {
            entities_.push_back({CachedEntity::Kind::decoy, entity, Weapon::none});
        } else if (class_name == cs2::class_names::chicken) {
            entities_.push_back({CachedEntity::Kind::chicken, entity, Weapon::none});
        } else {
            const auto entity_identity = process_.try_read<std::uintptr_t>(entity + 0x10);
            if (!entity_identity || *entity_identity < 0x10000 ||
                (*entity_identity >> 48U) != 0) {
                continue;
            }
            const auto identity_name = process_.try_read<std::uintptr_t>(*entity_identity + 0x20);
            if (!identity_name || *identity_name < 0x10000 ||
                (*identity_name >> 48U) != 0) {
                continue;
            }
            const auto name = process_.read_string(*identity_name);
            if (!name.starts_with("weapon_")) continue;

            const auto owner = process_.read<std::int32_t>(
                entity + offsets_.entity.owner_entity
            );
            if (owner != -1) continue;

            const auto item_address = entity + offsets_.weapon.attribute_manager +
                offsets_.weapon.item + offsets_.econ_item_view.item_definition_index;
            const auto weapon_index = process_.read<std::uint16_t>(item_address);
            entities_.push_back({
                CachedEntity::Kind::weapon, entity, weapon_from_index(weapon_index)
            });
        }
    }
}

bool GameReader::is_ffa() const {
    return process_.read<std::uint8_t>(offsets_.convar.ffa + 0x58) == 1;
}

float GameReader::current_time() const {
    const auto global_vars = process_.read<std::uintptr_t>(offsets_.direct.global_vars);
    if (global_vars == 0) return 0.0F;
    return process_.read<float>(global_vars + 0x30);
}

std::string GameReader::current_map() const {
    const auto global_vars = process_.read<std::uintptr_t>(offsets_.direct.global_vars);
    if (global_vars == 0) return {};
    const auto map_name = process_.read<std::uintptr_t>(global_vars + 0x198);
    return map_name == 0 ? std::string{} : process_.read_string(map_name);
}

std::string GameReader::build_identifier() const {
    if (offsets_.direct.build_date == 0) return {};
    return std::to_string(process_.read<std::uint32_t>(offsets_.direct.build_date));
}

void GameReader::update_counter(
    std::optional<std::int32_t>& previous,
    const std::optional<std::int32_t> current,
    std::uint64_t& sequence
) {
    if (!current || *current < 0) {
        previous.reset();
        return;
    }
    if (previous && *current > *previous) {
        sequence += static_cast<std::uint64_t>(
            static_cast<std::int64_t>(*current) - static_cast<std::int64_t>(*previous)
        );
    }
    previous = current;
}


void GameReader::apply_recoil(const RcsConfig& config, const Player& local_player) {
    if (!config.enabled) return;

    const auto weapon_type = local_player.weapon_class(*this);
    if (weapon_type == WeaponClass::unknown ||
        weapon_type == WeaponClass::knife ||
        weapon_type == WeaponClass::grenade ||
        weapon_type == WeaponClass::pistol ||
        weapon_type == WeaponClass::shotgun) {
        return;
    }

    const auto shots = local_player.shots_fired(*this);
    auto punch = weapon_type == WeaponClass::sniper ? Vec2{} : local_player.aim_punch(*this);
    if (weapon_type != WeaponClass::sniper &&
        punch.x == 0.0F && punch.y == 0.0F && shots > 1) {
        punch = recoil_.previous;
    }

    if (shots < 1) {
        recoil_.previous = punch;
        recoil_.unaccounted = {};
        recoil_.reset_smoothing();
        return;
    }

    const auto sensitivity = process_.read<float>(offsets_.convar.sensitivity + 0x58) *
        local_player.fov_multiplier(*this);
    if (!std::isfinite(sensitivity) || std::abs(sensitivity) < 0.0001F) {
        recoil_.previous = punch;
        recoil_.unaccounted = {};
        recoil_.reset_smoothing();
        return;
    }

    const Vec2 mouse_angle{
        (punch.y - recoil_.previous.y) / sensitivity * 100.0F,
        -(punch.x - recoil_.previous.x) / sensitivity * 100.0F
    };
    const Vec2 strength{
        std::clamp(config.strength.x, 0.0F, 1.0F),
        std::clamp(config.strength.y, 0.0F, 1.0F)
    };
    const Vec2 desired{
        mouse_angle.x * strength.x + recoil_.unaccounted.x,
        mouse_angle.y * strength.y + recoil_.unaccounted.y
    };
    recoil_.previous = punch;

    const Vec2 raw_acceleration{
        desired.x - recoil_.velocity.x,
        desired.y - recoil_.velocity.y
    };
    const Vec2 track{raw_acceleration.x * 0.65F, raw_acceleration.y * 0.55F};

    auto weighted_average = [this](const bool x_axis) {
        if (recoil_.acceleration_history.empty()) return 0.0F;
        float sum = 0.0F;
        float weight_sum = 0.0F;
        for (std::size_t i = 0; i < recoil_.acceleration_history.size(); ++i) {
            const float weight = 1.0F + static_cast<float>(i) * 0.15F;
            const auto& value = recoil_.acceleration_history[i];
            sum += (x_axis ? value.x : value.y) * weight;
            weight_sum += weight;
        }
        return weight_sum > 0.0F ? sum / weight_sum : 0.0F;
    };

    auto clamp_axis = [&](const float value, const bool x_axis) {
        const float multiplier = x_axis ? 3.0F : 2.5F;
        const float minimum = x_axis ? 4.0F : 1.5F;
        const float maximum = x_axis ? 20.0F : 8.0F;
        const float fallback = x_axis ? 10.0F : 5.0F;
        const float decay = x_axis ? 0.15F : 0.30F;
        float max_acceleration = fallback;
        if (recoil_.acceleration_history.size() >= 3) {
            max_acceleration = std::clamp(
                weighted_average(x_axis) * multiplier, minimum, maximum
            );
        }
        if (std::abs(value) <= max_acceleration) return value;
        const float excess = std::abs(value) - max_acceleration;
        return std::copysign(
            max_acceleration + excess * std::exp(-excess * decay), value
        );
    };

    const Vec2 clamped{
        clamp_axis(track.x, true),
        clamp_axis(track.y, false)
    };
    recoil_.velocity.x += clamped.x;
    recoil_.velocity.y += clamped.y;

    if (std::abs(clamped.x) < 25.0F && std::abs(clamped.y) < 25.0F) {
        recoil_.acceleration_history.push_front({
            std::abs(clamped.x), std::abs(clamped.y)
        });
        while (recoil_.acceleration_history.size() > 12) {
            recoil_.acceleration_history.pop_back();
        }
    }

    const Vec2 ready{
        std::trunc(recoil_.velocity.x),
        std::trunc(recoil_.velocity.y)
    };
    recoil_.unaccounted = {
        desired.x - ready.x,
        desired.y - ready.y
    };
    (void)MouseInput::move_relative(
        static_cast<int>(ready.x),
        static_cast<int>(ready.y)
    );
}

void GameReader::apply_config(const Config& config) {
    if (input_.just_pressed(config.player.esp_hotkey)) {
        esp_active_ = !esp_active_;
    }

    const auto local = Player::local(*this);
    if (local) {
        if (config.misc.no_flash) {
            const float target_alpha = std::clamp(config.misc.max_flash_alpha, 0.0F, 255.0F);
            const auto address = local->pawn().address() + offsets_.pawn.flash_alpha;
            const auto current_alpha = process_.read<float>(address);
            if (std::isfinite(current_alpha) && current_alpha != target_alpha) {
                (void)process_.write(address, target_alpha);
            }
        }

        if (config.misc.fov_changer && !local->scoped(*this)) {
            const auto services = process_.read<std::uintptr_t>(
                local->pawn().address() + offsets_.pawn.camera_services
            );
            if (services != 0) {
                const auto address = services + offsets_.camera_services.fov;
                const auto target_fov = std::clamp(config.misc.desired_fov, 1U, 179U);
                const auto current_fov = process_.read<std::uint32_t>(address);
                if (current_fov != 0 && current_fov != target_fov) {
                    (void)process_.write(address, target_fov);
                }
            }
        }

    }

    for (const auto& entity : entities_) {
        if (entity.kind != CachedEntity::Kind::smoke) continue;

        if (config.misc.no_smoke) {
            const auto address = entity.address + offsets_.smoke.did_smoke_effect;
            if (process_.read<std::uint8_t>(address) == 0) {
                const std::uint8_t enabled = 1;
                (void)process_.write(address, enabled);
            }
        }

        if (config.misc.change_smoke_color) {
            const auto address = entity.address + offsets_.smoke.smoke_color;
            const std::array<float, 3> wanted{
                static_cast<float>(config.misc.smoke_color.r),
                static_cast<float>(config.misc.smoke_color.g),
                static_cast<float>(config.misc.smoke_color.b)
            };
            const auto current = process_.read<std::array<float, 3>>(address);
            if (current != wanted) (void)process_.write(address, wanted);
        }
    }
}


const AimbotConfig& GameReader::selected_aimbot_config(
    const Config& config, const Weapon weapon
) const {
    const auto found = config.aim.weapons.find(weapon);
    if (found != config.aim.weapons.end() && found->second.aimbot.enable_override) {
        return found->second.aimbot;
    }
    return config.aim.global.aimbot;
}

const RcsConfig& GameReader::selected_rcs_config(
    const Config& config, const Weapon weapon
) const {
    const auto found = config.aim.weapons.find(weapon);
    if (found != config.aim.weapons.end() && found->second.rcs.enable_override) {
        return found->second.rcs;
    }
    return config.aim.global.rcs;
}

const TriggerbotConfig& GameReader::selected_triggerbot_config(
    const Config& config, const Weapon weapon
) const {
    const auto found = config.aim.weapons.find(weapon);
    if (found != config.aim.weapons.end() && found->second.triggerbot.enable_override) {
        return found->second.triggerbot;
    }
    return config.aim.global.triggerbot;
}

bool GameReader::check_hotkey(const KeyMode mode, const KeyCode key, bool& active) const {
    if (mode == KeyMode::hold) return input_.is_pressed(key);
    if (input_.just_pressed(key)) active = !active;
    return active;
}

float GameReader::distance_scale(const float distance) const noexcept {
    return distance > 500.0F ? 1.0F : 5.0F - (distance / 125.0F);
}

bool GameReader::target_is_enemy(const Player& local_player, const Player& target) const {
    return target.valid(*this) &&
        (is_ffa() || target.pawn().team(*this) != local_player.pawn().team(*this));
}

bool GameReader::find_target(const Config& config, const Player& local_player) {
    const auto& settings = selected_aimbot_config(config, local_player.weapon(*this));
    if (!is_playing(local_player.pawn().team(*this))) {
        target_.reset();
        return false;
    }

    const auto weapon_type = local_player.weapon_class(*this);
    const auto shots = local_player.shots_fired(*this);
    Vec2 punch = local_player.aim_punch(*this);
    punch.x *= 2.0F;
    punch.y *= 2.0F;
    if (weapon_type == WeaponClass::sniper) {
        punch = {};
    } else if (punch.x == 0.0F && punch.y == 0.0F && shots > 1) {
        punch = target_.previous_aim_punch;
    }
    target_.previous_aim_punch = punch;

    if (settings.bones.empty() || players_.empty()) {
        target_.reset();
        target_.previous_aim_punch = punch;
        return false;
    }

    const auto view_angles = local_player.view_angles(*this);
    const auto eye_position = local_player.eye_position(*this);
    const bool ffa = is_ffa();

    std::optional<Player> best_player;
    Vec2 best_angle{};
    float best_fov = std::numeric_limits<float>::max();
    float best_distance = std::numeric_limits<float>::max();
    std::size_t best_bone = 0;

    for (const auto& player : players_) {
        if (!player.valid(*this) ||
            (!ffa && !settings.target_friendlies &&
             player.pawn().team(*this) == local_player.pawn().team(*this))) {
            continue;
        }

        const auto velocity = player.pawn().velocity(*this);
        for (const auto bone : settings.bones) {
            const auto bone_index = static_cast<std::size_t>(bone);
            auto bone_position = player.bone_position(*this, bone_index);
            const float prediction = std::clamp(settings.prediction_time, 0.0F, 0.25F);
            bone_position.x += velocity.x * prediction;
            bone_position.y += velocity.y * prediction;
            bone_position.z += velocity.z * prediction;

            // The Rust client uses BVH line-of-sight when available and spotted-state
            // data otherwise. The C++ BVH port is still pending, so use the same
            // spotted-state fallback for now.
            if (settings.visibility_check && !player.visible(*this, local_player)) {
                continue;
            }

            const Vec3 direction{
                bone_position.x - eye_position.x,
                bone_position.y - eye_position.y,
                bone_position.z - eye_position.z
            };
            const float distance = std::sqrt(
                direction.x * direction.x + direction.y * direction.y + direction.z * direction.z
            );
            if (distance <= 0.001F) continue;

            const float inverse_length = 1.0F / distance;
            const Vec3 normalized{
                direction.x * inverse_length,
                direction.y * inverse_length,
                direction.z * inverse_length
            };
            const auto raw_angle = math::angles_from_vector(normalized);
            Vec2 aim_angle{
                raw_angle.x - punch.x,
                raw_angle.y - punch.y
            };
            math::clamp_angles(aim_angle);

            const float fov = math::angles_to_fov(view_angles, aim_angle);
            const float fov_limit = settings.fov *
                (settings.distance_adjusted_fov ? distance_scale(distance) : 1.0F);
            if (!std::isfinite(fov) || fov > fov_limit) continue;

            const bool better = settings.targeting_mode == TargetingMode::fov
                ? fov < best_fov
                : distance < best_distance;
            if (better) {
                best_player = player;
                best_angle = aim_angle;
                best_fov = fov;
                best_distance = distance;
                best_bone = bone_index;
            }
        }
    }

    target_.reset();
    target_.previous_aim_punch = punch;
    if (best_player) {
        target_.player = *best_player;
        target_.angle = best_angle;
        target_.distance = best_distance;
        target_.bone_index = best_bone;
        return true;
    }
    return false;
}

bool GameReader::update_aimbot(const Config& config, const Player& local_player) {
    const auto& settings = selected_aimbot_config(config, local_player.weapon(*this));
    if (!settings.enabled) {
        aim_.inertia = {};
        return false;
    }

    if (!check_hotkey(settings.mode, config.aim.aimbot_hotkey, aim_.active)) {
        aim_.inertia = {};
        return false;
    }

    if (!target_.player || !target_.player->valid(*this)) return false;

    const auto weapon_type = local_player.weapon_class(*this);
    if (weapon_type == WeaponClass::unknown ||
        weapon_type == WeaponClass::knife ||
        weapon_type == WeaponClass::grenade) {
        return false;
    }

    if (settings.flash_check && local_player.flashed(*this)) return false;
    if (local_player.shots_fired(*this) < settings.start_bullet) return false;

    const auto view_angles = local_player.view_angles(*this);
    Vec2 aim_angles{
        view_angles.x - target_.angle.x,
        view_angles.y - target_.angle.y
    };
    if (aim_angles.y < -180.0F) aim_angles.y += 360.0F;
    math::clamp_angles(aim_angles);

    const float sensitivity = process_.read<float>(offsets_.convar.sensitivity + 0x58) *
        local_player.fov_multiplier(*this);
    if (!std::isfinite(sensitivity) || sensitivity <= std::numeric_limits<float>::epsilon()) {
        aim_.inertia = {};
        return false;
    }

    const float smooth = std::clamp(settings.smooth + 1.0F, 1.0F, 20.0F);
    const Vec2 desired{
        (aim_angles.y / sensitivity * 45.45F) / smooth,
        (-aim_angles.x / sensitivity * 45.45F) / smooth
    };
    const float alpha = 1.0F - std::clamp(settings.inertia, 0.0F, 1.0F) * 0.5F;
    aim_.inertia.x += (desired.x - aim_.inertia.x) * alpha;
    aim_.inertia.y += (desired.y - aim_.inertia.y) * alpha;

#ifndef DEADLOCKED_READ_ONLY
    (void)MouseInput::move_relative(
        static_cast<int>(aim_.inertia.x),
        static_cast<int>(aim_.inertia.y)
    );
#endif
    recoil_.previous = local_player.aim_punch(*this);
    return true;
}

void GameReader::cancel_triggerbot() noexcept {
    if (trigger_.mouse_down) (void)MouseInput::left_release();
    trigger_.shot_start.reset();
    trigger_.shot_end.reset();
    trigger_.target_pawn = 0;
    trigger_.mouse_down = false;
    trigger_.shot_duration = std::chrono::milliseconds::zero();
}

void GameReader::update_triggerbot(const Config& config, const Player& local_player) {
    const auto& settings = selected_triggerbot_config(config, local_player.weapon(*this));
    if (!settings.enabled ||
        !check_hotkey(settings.mode, config.aim.triggerbot_hotkey, trigger_.active)) {
        if (!settings.enabled) trigger_.active = false;
        cancel_triggerbot();
        return;
    }

    if (!local_player.valid(*this) ||
        (settings.flash_check && local_player.flashed(*this)) ||
        (settings.scope_check &&
            local_player.weapon_class(*this) == WeaponClass::sniper &&
            !local_player.scoped(*this)) ||
        (settings.velocity_check &&
            [&] {
                const auto v = local_player.pawn().velocity(*this);
                return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) >
                    settings.velocity_threshold;
            }()) ||
        local_player.clip_ammo(*this) <= 0) {
        cancel_triggerbot();
        return;
    }

    std::optional<Player> target;
    const auto crosshair_index = process_.read<std::int32_t>(
        local_player.pawn().address() + offsets_.pawn.crosshair_entity
    );
    if (crosshair_index != -1 && crosshair_index >= 0) {
        const auto entity = Player::client_entity(*this, static_cast<std::size_t>(crosshair_index));
        if (entity) {
            Player candidate(0, *entity);
            if (target_is_enemy(local_player, candidate)) target = candidate;
        }
    }

    if (!target) {
        cancel_triggerbot();
        return;
    }

    if (settings.head_only) {
        const auto head = target->bone_position(*this, static_cast<std::size_t>(Bones::head));
        const auto eye = local_player.eye_position(*this);
        const Vec3 direction{head.x-eye.x,head.y-eye.y,head.z-eye.z};
        const float distance = std::sqrt(
            direction.x*direction.x + direction.y*direction.y + direction.z*direction.z
        );
        if (distance <= 0.001F) {
            cancel_triggerbot();
            return;
        }
        const float inverse = 1.0F / distance;
        const Vec3 normalized{direction.x*inverse,direction.y*inverse,direction.z*inverse};
        const auto target_angle = math::angles_from_vector(normalized);
        const float fov = math::angles_to_fov(local_player.view_angles(*this), target_angle);
        const float head_radius_fov = 3.5F / distance * 100.0F;
        if (fov > head_radius_fov) {
            cancel_triggerbot();
            return;
        }
    }

    if (trigger_.target_pawn != 0 && trigger_.target_pawn != target->pawn().address()) {
        cancel_triggerbot();
    }
    trigger_.target_pawn = target->pawn().address();
    if (trigger_.shot_start || trigger_.shot_end) return;

    const auto start = std::min(settings.delay_min, settings.delay_max);
    const auto end = std::max(settings.delay_min, settings.delay_max);
    const double mean = (static_cast<double>(start) + static_cast<double>(end)) * 0.5;
    const double deviation = (static_cast<double>(end) - static_cast<double>(start)) * 0.5;
    double sampled = mean;
    if (deviation > 0.0) {
        std::normal_distribution<double> normal(mean, deviation);
        sampled = normal(trigger_.random);
    }
    const auto delay = std::chrono::milliseconds(
        static_cast<std::int64_t>(std::max(0.0, sampled))
    );
    trigger_.shot_duration = std::chrono::milliseconds(settings.shot_duration);
    trigger_.shot_start = std::chrono::steady_clock::now() + delay;
}

void GameReader::update_triggerbot_shoot() {
    const auto now = std::chrono::steady_clock::now();
    if (trigger_.shot_start && now >= *trigger_.shot_start) {
#ifndef DEADLOCKED_READ_ONLY
        (void)MouseInput::left_press();
#endif
        trigger_.mouse_down = true;
        trigger_.shot_start.reset();
        trigger_.shot_end = now + trigger_.shot_duration;
    }

    if (trigger_.shot_end && now >= *trigger_.shot_end) {
        if (trigger_.mouse_down) (void)MouseInput::left_release();
        trigger_.mouse_down = false;
        trigger_.shot_end.reset();
    }
}

bool GameReader::update(Data& output, const Config& config) {
    input_.update();
    output.players.clear();
    output.friendlies.clear();
    output.spectators.clear();
    output.entities.clear();
    output.map_build_date.clear();
    output.bvh_available = false;

    if (!valid()) {
        output.in_game = false;
        output.weapon = Weapon::none;
        return false;
    }

    const auto now = std::chrono::steady_clock::now();
    if (last_cache_.time_since_epoch().count() == 0 ||
        now - last_cache_ > std::chrono::milliseconds(200)) {
        cache_entities();
        last_cache_ = now;
    }

    apply_config(config);

    const auto bounds = process_.window_bounds();
    if (bounds) {
        output.window_position = {
            static_cast<float>(bounds->x), static_cast<float>(bounds->y)
        };
        output.window_size = {
            static_cast<float>(bounds->width), static_cast<float>(bounds->height)
        };
    } else {
        output.window_position = {};
        output.window_size = {1.0F, 1.0F};
    }

    const auto local = Player::local(*this);
    if (!local) {
        previous_hits_.reset();
        previous_kills_.reset();
        output.weapon = Weapon::none;
        output.in_game = false;
        return false;
    }

    const auto spectator = local->spectator_target(*this);
    if (!spectator && (!is_playing(local->pawn().team(*this)) || local->pawn().health(*this) <= 0)) {
        previous_hits_.reset();
        previous_kills_.reset();
        output.weapon = Weapon::none;
        output.in_game = false;
        output.esp_active = config.player.enabled && esp_active_;
        return false;
    }

    const Player& observer = spectator ? *spectator : *local;
    const auto local_team = observer.pawn().team(*this);

    const bool target_found = find_target(config, *local);
    const bool aimbot_active = !spectator && update_aimbot(config, *local);
    if (!aimbot_active) {
        const auto& rcs = selected_rcs_config(config, local->weapon(*this));
#ifndef DEADLOCKED_READ_ONLY
        apply_recoil(rcs, *local);
#endif
    }
#ifndef DEADLOCKED_READ_ONLY
    if (!spectator) update_triggerbot(config, *local);
    else cancel_triggerbot();
    update_triggerbot_shoot();
#else
    cancel_triggerbot();
#endif
    (void)target_found;
    update_counter(previous_hits_, local->total_hits(*this), output.hit_sequence);
    update_counter(previous_kills_, local->round_kills(*this), output.kill_sequence);
    const bool ffa = is_ffa();

    for (const auto& player : players_) {
        if (spectator && player.pawn().address() == observer.pawn().address()) continue;
        auto player_data = player.make_data(*this, observer, false);
        if (!ffa && player_data.team == local_team) {
            output.friendlies.push_back(std::move(player_data));
        } else {
            output.players.push_back(std::move(player_data));
        }
    }

    for (const auto& player : dead_players_) {
        const auto target = player.spectator_target(*this);
        if (target && target->pawn().address() == observer.pawn().address()) {
            output.spectators.push_back(player.name(*this));
        }
    }

    output.local_player = local->make_data(*this, *local, true);
    output.local_player.team = local_team;
    output.local_player.position = observer.pawn().position(*this);
    output.weapon = local->weapon(*this);
    output.in_game = true;
    output.is_ffa = ffa;
    output.map_name = current_map();
    output.map_build_date = build_identifier();
    output.bvh_available = false;
    const auto& active_aim_settings = selected_aimbot_config(config, local->weapon(*this));
    const auto& active_trigger_settings = selected_triggerbot_config(config, local->weapon(*this));
    output.aimbot_active = active_aim_settings.mode == KeyMode::toggle && aim_.active;
    output.triggerbot_active = active_trigger_settings.mode == KeyMode::toggle && trigger_.active;
    output.grenade_align_active = input_.is_pressed(config.aim.grenade_align.hotkey);
    output.esp_active = config.player.enabled && esp_active_;
    output.view_matrix = process_.read<Mat4>(offsets_.direct.view_matrix);
    output.view_angles = local->view_angles(*this);

    if (planted_c4_) {
        const auto address = planted_c4_->address();
        output.bomb.planted = process_.read<std::uint8_t>(
            address + offsets_.planted_c4.is_ticking
        ) != 0;
        const auto blow_time = process_.read<float>(address + offsets_.planted_c4.blow_time);
        output.bomb.timer = std::max(blow_time - current_time(), 0.0F);
        output.bomb.position = planted_c4_->position(*this);
        output.bomb.being_defused = process_.read<std::uint8_t>(
            address + offsets_.planted_c4.being_defused
        ) != 0;
        const auto defuse_time = process_.read<float>(
            address + offsets_.planted_c4.defuse_time_left
        );
        output.bomb.defuse_remain_time = std::max(defuse_time - current_time(), 0.0F);
    } else {
        output.bomb.planted = false;
        output.bomb.timer = 0.0F;
        output.bomb.being_defused = false;
        output.bomb.defuse_remain_time = 0.0F;
    }

    for (const auto& entity : entities_) {
        switch (entity.kind) {
        case CachedEntity::Kind::weapon: {
            WeaponInfo info;
            info.weapon = entity.weapon;
            info.position = BaseEntity(entity.address).position(*this);
            info.ammo = {
                process_.read<std::int32_t>(entity.address + offsets_.weapon.clip_primary),
                process_.read<std::int32_t>(entity.address + offsets_.weapon.reserve_ammo)
            };
            output.entities.push_back({std::move(info)});
            break;
        }
        case CachedEntity::Kind::inferno: {
            InfernoInfo info;
            info.entity = entity.address;
            info.position = BaseEntity(entity.address).position(*this);
            const bool burning = process_.read<std::uint8_t>(
                entity.address + offsets_.inferno.is_burning
            ) != 0;
            const auto count = process_.read<std::int32_t>(
                entity.address + offsets_.inferno.fire_count
            );
            if (burning && count >= 0 && count <= 64) {
                info.hull = process_.read_typed_vector<Vec3>(
                    entity.address + offsets_.inferno.fire_positions, sizeof(Vec3),
                    static_cast<std::size_t>(count)
                );
            }
            output.entities.push_back({std::move(info)});
            break;
        }
        case CachedEntity::Kind::smoke: {
            GrenadeInfo info{entity.address, BaseEntity(entity.address).position(*this), "Smoke"};
            output.entities.push_back({GrenadeEntity{GrenadeKind::smoke, std::move(info)}});
            break;
        }
        case CachedEntity::Kind::molotov: {
            MolotovInfo info;
            info.entity = entity.address;
            info.position = BaseEntity(entity.address).position(*this);
            info.is_incendiary = process_.read<std::uint8_t>(
                entity.address + offsets_.molotov.is_incendiary
            ) != 0;
            output.entities.push_back({std::move(info)});
            break;
        }
        case CachedEntity::Kind::flashbang: {
            GrenadeInfo info{entity.address, BaseEntity(entity.address).position(*this), "Flashbang"};
            output.entities.push_back({GrenadeEntity{GrenadeKind::flashbang, std::move(info)}});
            break;
        }
        case CachedEntity::Kind::he_grenade: {
            GrenadeInfo info{entity.address, BaseEntity(entity.address).position(*this), "HE Grenade"};
            output.entities.push_back({GrenadeEntity{GrenadeKind::he_grenade, std::move(info)}});
            break;
        }
        case CachedEntity::Kind::decoy: {
            GrenadeInfo info{entity.address, BaseEntity(entity.address).position(*this), "Decoy"};
            output.entities.push_back({GrenadeEntity{GrenadeKind::decoy, std::move(info)}});
            break;
        }
        case CachedEntity::Kind::chicken: {
            ChickenInfo info;
            const BaseEntity chicken(entity.address);
            info.position = chicken.position(*this);
            info.visible = false;
            const auto node = chicken.game_scene_node(*this);
            const auto bone_data = node == 0 ? 0 : process_.read<std::uintptr_t>(
                node + offsets_.game_scene_node.model_state + 0x80
            );
            if (bone_data != 0) {
                const auto positions = process_.read_typed_vector<Vec3>(bone_data, 32, 48);
                constexpr std::array<ChickenBones, 22> chicken_bones{
                    ChickenBones::pelvis, ChickenBones::spine0, ChickenBones::spine1,
                    ChickenBones::neck0, ChickenBones::neck1, ChickenBones::neck2,
                    ChickenBones::head, ChickenBones::clav_l, ChickenBones::wing0_l,
                    ChickenBones::wing1_l, ChickenBones::wing2_l, ChickenBones::clav_r,
                    ChickenBones::wing0_r, ChickenBones::wing1_r, ChickenBones::wing2_r,
                    ChickenBones::leg0_l, ChickenBones::leg1_l, ChickenBones::leg2_l,
                    ChickenBones::foot_l, ChickenBones::leg0_r, ChickenBones::leg1_r,
                    ChickenBones::leg2_r
                };
                for (const auto bone : chicken_bones) {
                    const auto index = static_cast<std::size_t>(bone);
                    if (index < positions.size()) info.bones.emplace(bone, positions[index]);
                }
                if (static_cast<std::size_t>(ChickenBones::foot_r) < positions.size()) {
                    info.bones.emplace(ChickenBones::foot_r,
                        positions[static_cast<std::size_t>(ChickenBones::foot_r)]);
                }
            }
            output.entities.push_back({std::move(info)});
            break;
        }
        }
    }

    return true;
}

} // namespace deadlocked::win32

#endif // _WIN32
