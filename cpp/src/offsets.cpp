#include "deadlocked/offsets.hpp"

#if defined(_WIN32)

#include <cstdint>

namespace deadlocked::win32 {

std::optional<Offsets> Offsets::find(const Process& process) {
    Offsets offsets{};
    // Required Windows module handles.
    { const auto value = process.module_base(cs2::client_library); if (!value) return std::nullopt; offsets.library.client = *value; }
    { const auto value = process.module_base(cs2::engine_library); if (!value) return std::nullopt; offsets.library.engine = *value; }
    { const auto value = process.module_base(cs2::tier0_library); if (!value) return std::nullopt; offsets.library.tier0 = *value; }
    { const auto value = process.module_base(cs2::input_library); if (!value) return std::nullopt; offsets.library.input = *value; }
    { const auto value = process.module_base(cs2::sdl_library); if (!value) return std::nullopt; offsets.library.sdl = *value; }
    { const auto value = process.module_base(cs2::schema_library); if (!value) return std::nullopt; offsets.library.schema = *value; }
    { const auto value = process.module_base(cs2::physics_library); if (!value) return std::nullopt; offsets.library.physics = *value; }

    // Interfaces and pointer-derived globals.
    { const auto value = process.interface_offset(offsets.library.engine, "GameResourceServiceClientV0"); if (!value) return std::nullopt; offsets.interface.resource = *value; }
    offsets.interface.entity = process.read<std::uintptr_t>(offsets.interface.resource + 0x50) + 0x10;
    { const auto value = process.interface_offset(offsets.library.tier0, "VEngineCvar0"); if (!value) return std::nullopt; offsets.interface.cvar = *value; }
    offsets.interface.input = 0; // Windows uses native polling/window APIs.

    // Direct signatures. Required scans stop offset discovery; optional scans leave 0.
    { const auto match = process.scan("48 8B 05 ? ? ? ? 41 89 BE", offsets.library.client); if (!match) return std::nullopt; offsets.direct.local_player = process.relative_address(*match, 0x03, 0x08); }
    offsets.direct.button_state = 0; // Resolved from native Windows window/input events.
    { const auto match = process.scan("48 8D 0D ? ? ? ? 48 C1 E0 06", offsets.library.client); if (!match) return std::nullopt; offsets.direct.view_matrix = process.relative_address(*match, 0x03, 0x07); }
    offsets.direct.sdl_window = 0; // Resolved from native Windows window/input events.
    { const auto match = process.scan("48 89 15 ? ? ? ? 48 89 42", offsets.library.client); if (!match) return std::nullopt; offsets.direct.global_vars = process.relative_address(*match, 0x03, 0x07); }
    { const auto match = process.scan("48 8B 0D ? ? ? ? 0F 57 C0 48 89", offsets.library.client); offsets.direct.vphys_world = match ? process.read<std::uintptr_t>(process.relative_address(*match, 3, 7)) : 0; }
    { const auto match = process.scan("48 8B 0D ? ? ? ? 48 C1 E0 05 48 03 41 28 C3", offsets.library.client); offsets.direct.surface_properties = match ? process.read<std::uintptr_t>(process.relative_address(*match, 3, 7)) : 0; }
    { const auto match = process.scan("89 05 ? ? ? ? 48 8D 0D ? ? ? ? FF 15 ? ? ? ? 48 8B 0D", offsets.library.engine); offsets.direct.build_date = match ? process.relative_address(*match, 2, 6) : 0; }

    // Console variables.
    { const auto value = process.find_convar(offsets.interface.cvar, "mp_teammates_are_enemies"); if (!value) return std::nullopt; offsets.convar.ffa = *value; }
    { const auto value = process.find_convar(offsets.interface.cvar, "sensitivity"); if (!value) return std::nullopt; offsets.convar.sensitivity = *value; }

    const auto schema = Schema::create(process, offsets.library.schema);
    if (!schema) return std::nullopt;
    const auto* client = schema->get_library("client.dll");
    const auto* physics = schema->get_library("vphysics2.dll");
    if (client == nullptr || physics == nullptr) return std::nullopt;

    { const auto value = client->get("CBasePlayerController", "m_steamID"); if (!value) return std::nullopt; offsets.controller.steam_id = *value; }
    { const auto value = client->get("CCSPlayerController", "m_pInGameMoneyServices"); if (!value) return std::nullopt; offsets.controller.money_services = *value; }
    { const auto value = client->get("CCSPlayerController_InGameMoneyServices", "m_iAccount"); if (!value) return std::nullopt; offsets.controller.money = *value; }
    { const auto value = client->get("CCSPlayerController", "m_iCompTeammateColor"); if (!value) return std::nullopt; offsets.controller.color = *value; }
    { const auto value = client->get("CBasePlayerController", "m_iszPlayerName"); if (!value) return std::nullopt; offsets.controller.name = *value; }
    { const auto value = client->get("CBasePlayerController", "m_hPawn"); if (!value) return std::nullopt; offsets.controller.pawn = *value; }
    { const auto value = client->get("CBasePlayerController", "m_iDesiredFOV"); if (!value) return std::nullopt; offsets.controller.desired_fov = *value; }
    { const auto value = client->get("CCSPlayerController", "m_iCompetitiveRanking"); if (!value) return std::nullopt; offsets.controller.rank = *value; }
    { const auto value = client->get("CCSPlayerController", "m_iCompetitiveRankType"); if (!value) return std::nullopt; offsets.controller.rank_type = *value; }
    { const auto value = client->get("CCSPlayerController", "m_pActionTrackingServices"); if (!value) return std::nullopt; offsets.controller.action_tracking_services = *value; }
    { const auto value = client->get("C_BaseEntity", "m_nSubclassID"); if (!value) return std::nullopt; offsets.entity.subclass_vdata = *value + 0x08; }
    { const auto value = client->get("C_BaseEntity", "m_hOwnerEntity"); if (!value) return std::nullopt; offsets.entity.owner_entity = *value; }
    { const auto value = client->get("C_BaseEntity", "m_iHealth"); if (!value) return std::nullopt; offsets.entity.health = *value; }
    { const auto value = client->get("C_BaseEntity", "m_iMaxHealth"); if (!value) return std::nullopt; offsets.entity.max_health = *value; }
    { const auto value = client->get("C_BaseEntity", "m_iTeamNum"); if (!value) return std::nullopt; offsets.entity.team = *value; }
    { const auto value = client->get("C_BaseEntity", "m_lifeState"); if (!value) return std::nullopt; offsets.entity.life_state = *value; }
    { const auto value = client->get("C_BaseEntity", "m_pGameSceneNode"); if (!value) return std::nullopt; offsets.entity.game_scene_node = *value; }
    { const auto value = client->get("C_BaseEntity", "m_vecVelocity"); if (!value) return std::nullopt; offsets.entity.velocity = *value; }
    { const auto value = client->get("C_BaseEntity", "m_pCollision"); if (!value) return std::nullopt; offsets.entity.collision = *value; }
    { const auto value = client->get("CCollisionProperty", "m_vecMins"); if (!value) return std::nullopt; offsets.collision.mins = *value; }
    { const auto value = client->get("CCollisionProperty", "m_vecMaxs"); if (!value) return std::nullopt; offsets.collision.maxs = *value; }
    { const auto value = client->get("C_BasePlayerPawn", "m_hController"); if (!value) return std::nullopt; offsets.pawn.controller = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_ArmorValue"); if (!value) return std::nullopt; offsets.pawn.armor = *value; }
    { const auto value = client->get("C_BasePlayerPawn", "m_flFOVSensitivityAdjust"); if (!value) return std::nullopt; offsets.pawn.fov_multiplier = *value; }
    { const auto value = client->get("C_BaseModelEntity", "m_vecViewOffset"); if (!value) return std::nullopt; offsets.pawn.eye_offset = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_iShotsFired"); if (!value) return std::nullopt; offsets.pawn.shots_fired = *value; }
    { const auto value = client->get("C_BasePlayerPawn", "v_angle"); if (!value) return std::nullopt; offsets.pawn.view_angles = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_angEyeAngles"); if (!value) return std::nullopt; offsets.pawn.eye_angles = *value; }
    { const auto value = client->get("C_BaseEntity", "m_fFlags"); if (!value) return std::nullopt; offsets.pawn.flags = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_iIDEntIndex"); if (!value) return std::nullopt; offsets.pawn.crosshair_entity = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_bIsScoped"); if (!value) return std::nullopt; offsets.pawn.is_scoped = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_bGunGameImmunity"); if (!value) return std::nullopt; offsets.pawn.deathmatch_immunity = *value; }
    { const auto value = client->get("C_BasePlayerPawn", "m_pObserverServices"); if (!value) return std::nullopt; offsets.pawn.observer_services = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_entitySpottedState"); if (!value) return std::nullopt; offsets.pawn.spotted_state = *value; }
    { const auto value = client->get("C_CSPlayerPawnBase", "m_flFlashMaxAlpha"); if (!value) return std::nullopt; offsets.pawn.flash_alpha = *value; }
    { const auto value = client->get("C_CSPlayerPawnBase", "m_flFlashDuration"); if (!value) return std::nullopt; offsets.pawn.flash_duration = *value; }
    { const auto value = client->get("C_BasePlayerPawn", "m_pCameraServices"); if (!value) return std::nullopt; offsets.pawn.camera_services = *value; }
    { const auto value = client->get("C_BasePlayerPawn", "m_pItemServices"); if (!value) return std::nullopt; offsets.pawn.item_services = *value; }
    { const auto value = client->get("C_BasePlayerPawn", "m_pWeaponServices"); if (!value) return std::nullopt; offsets.pawn.weapon_services = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_pAimPunchServices"); if (!value) return std::nullopt; offsets.pawn.aim_punch_services = *value; }
    { const auto value = client->get("C_CSPlayerPawn", "m_pBulletServices"); if (!value) return std::nullopt; offsets.pawn.bullet_services = *value; }
    { const auto value = client->get("CGameSceneNode", "m_bDormant"); if (!value) return std::nullopt; offsets.game_scene_node.dormant = *value; }
    { const auto value = client->get("CGameSceneNode", "m_vecAbsOrigin"); if (!value) return std::nullopt; offsets.game_scene_node.origin = *value; }
    { const auto value = client->get("CGameSceneNode", "m_nodeToWorld"); if (!value) return std::nullopt; offsets.game_scene_node.node_to_world = *value; }
    { const auto value = client->get("CSkeletonInstance", "m_modelState"); if (!value) return std::nullopt; offsets.game_scene_node.model_state = *value; }
    { const auto value = client->get("CModelState", "m_ModelName"); if (!value) return std::nullopt; offsets.game_scene_node.model_name = *value; }
    { const auto value = client->get("C_SmokeGrenadeProjectile", "m_bDidSmokeEffect"); if (!value) return std::nullopt; offsets.smoke.did_smoke_effect = *value; }
    { const auto value = client->get("C_SmokeGrenadeProjectile", "m_vSmokeColor"); if (!value) return std::nullopt; offsets.smoke.smoke_color = *value; }
    { const auto value = client->get("C_MolotovProjectile", "m_bIsIncGrenade"); if (!value) return std::nullopt; offsets.molotov.is_incendiary = *value; }
    { const auto value = client->get("C_Inferno", "m_bFireIsBurning"); if (!value) return std::nullopt; offsets.inferno.is_burning = *value; }
    { const auto value = client->get("C_Inferno", "m_fireCount"); if (!value) return std::nullopt; offsets.inferno.fire_count = *value; }
    { const auto value = client->get("C_Inferno", "m_firePositions"); if (!value) return std::nullopt; offsets.inferno.fire_positions = *value; }
    { const auto value = client->get("EntitySpottedState_t", "m_bSpotted"); if (!value) return std::nullopt; offsets.spotted_state.spotted = *value; }
    { const auto value = client->get("EntitySpottedState_t", "m_bSpottedByMask"); if (!value) return std::nullopt; offsets.spotted_state.mask = *value; }
    { const auto value = client->get("CCSPlayerBase_CameraServices", "m_iFOV"); if (!value) return std::nullopt; offsets.camera_services.fov = *value; }
    { const auto value = client->get("CCSPlayer_ItemServices", "m_bHasDefuser"); if (!value) return std::nullopt; offsets.item_services.has_defuser = *value; }
    { const auto value = client->get("CCSPlayer_ItemServices", "m_bHasHelmet"); if (!value) return std::nullopt; offsets.item_services.has_helmet = *value; }
    { const auto value = client->get("CPlayer_WeaponServices", "m_hMyWeapons"); if (!value) return std::nullopt; offsets.weapon_services.weapons = *value; }
    { const auto value = client->get("CPlayer_WeaponServices", "m_hActiveWeapon"); if (!value) return std::nullopt; offsets.weapon_services.active_weapon = *value; }
    { const auto value = client->get("CCSPlayer_AimPunchServices", "m_unpredictableBaseTick"); if (!value) return std::nullopt; offsets.aim_punch_services.aim_punch_cache = *value - 0x18; }
    { const auto value = client->get("CCSPlayerController_ActionTrackingServices", "m_iNumRoundKills"); if (!value) return std::nullopt; offsets.action_tracking.round_kills = *value; }
    { const auto value = client->get("CCSPlayerController_ActionTrackingServices", "m_flTotalRoundDamageDealt"); if (!value) return std::nullopt; offsets.action_tracking.round_damage = *value; }
    { const auto value = client->get("CCSPlayerController_ActionTrackingServices", "m_perRoundStats"); if (!value) return std::nullopt; offsets.action_tracking.per_round_stats = *value; }
    { const auto value = client->get("CCSPlayer_BulletServices", "m_totalHitsOnServer"); if (!value) return std::nullopt; offsets.bullet_services.total_hits = *value; }
    { const auto value = client->get("CSPerRoundStats_t", "m_iKills"); if (!value) return std::nullopt; offsets.per_round_stats.kills = *value; }
    { const auto value = client->get("CSPerRoundStats_t", "m_iDeaths"); if (!value) return std::nullopt; offsets.per_round_stats.deaths = *value; }
    { const auto value = client->get("CSPerRoundStats_t", "m_iAssists"); if (!value) return std::nullopt; offsets.per_round_stats.assists = *value; }
    { const auto value = client->get("CSPerRoundStats_t", "m_iDamage"); if (!value) return std::nullopt; offsets.per_round_stats.damage = *value; }
    { const auto* type = client->get_class("CSPerRoundStats_t"); if (type == nullptr) return std::nullopt; offsets.per_round_stats.size = static_cast<std::uintptr_t>(type->size()); }
    { const auto value = client->get("CPlayer_ObserverServices", "m_hObserverTarget"); if (!value) return std::nullopt; offsets.observer_services.target = *value; }
    { const auto value = client->get("C_EconItemView", "m_iItemDefinitionIndex"); if (!value) return std::nullopt; offsets.econ_item_view.item_definition_index = *value; }
    { const auto value = client->get("CModelState", "m_hModel"); if (!value) return std::nullopt; offsets.model_data.model = *value; }
    { const auto value = client->get("CSkeletonInstance", "m_nHitboxSet"); if (!value) return std::nullopt; offsets.model_data.hitbox_set = *value; }
    { const auto value = client->get("CCSWeaponBaseVData", "m_nDamage"); if (!value) return std::nullopt; offsets.weapon_vdata.damage = *value; }
    { const auto value = client->get("CCSWeaponBaseVData", "m_flHeadshotMultiplier"); if (!value) return std::nullopt; offsets.weapon_vdata.headshot_multiplier = *value; }
    { const auto value = client->get("CCSWeaponBaseVData", "m_flArmorRatio"); if (!value) return std::nullopt; offsets.weapon_vdata.armor_ratio = *value; }
    { const auto value = client->get("CCSWeaponBaseVData", "m_flPenetration"); if (!value) return std::nullopt; offsets.weapon_vdata.penetration = *value; }
    { const auto value = client->get("CCSWeaponBaseVData", "m_flRange"); if (!value) return std::nullopt; offsets.weapon_vdata.range = *value; }
    { const auto value = client->get("CCSWeaponBaseVData", "m_flRangeModifier"); if (!value) return std::nullopt; offsets.weapon_vdata.range_modifier = *value; }
    { const auto value = client->get("C_EconEntity", "m_AttributeManager"); if (!value) return std::nullopt; offsets.weapon.attribute_manager = *value; }
    { const auto value = client->get("C_AttributeContainer", "m_Item"); if (!value) return std::nullopt; offsets.weapon.item = *value; }
    { const auto value = client->get("C_EconItemView", "m_iItemDefinitionIndex"); if (!value) return std::nullopt; offsets.weapon.item_definition_index = *value; }
    { const auto value = client->get("C_BasePlayerWeapon", "m_iClip1"); if (!value) return std::nullopt; offsets.weapon.clip_primary = *value; }
    { const auto value = client->get("C_BasePlayerWeapon", "m_pReserveAmmo"); if (!value) return std::nullopt; offsets.weapon.reserve_ammo = *value; }
    { const auto value = client->get("C_PlantedC4", "m_bBombTicking"); if (!value) return std::nullopt; offsets.planted_c4.is_ticking = *value; }
    { const auto value = client->get("C_PlantedC4", "m_flC4Blow"); if (!value) return std::nullopt; offsets.planted_c4.blow_time = *value; }
    { const auto value = client->get("C_PlantedC4", "m_bBeingDefused"); if (!value) return std::nullopt; offsets.planted_c4.being_defused = *value; }
    { const auto value = client->get("C_PlantedC4", "m_bBombDefused"); if (!value) return std::nullopt; offsets.planted_c4.is_defused = *value; }
    { const auto value = client->get("C_PlantedC4", "m_bHasExploded"); if (!value) return std::nullopt; offsets.planted_c4.has_exploded = *value; }
    { const auto value = client->get("C_PlantedC4", "m_flDefuseCountDown"); if (!value) return std::nullopt; offsets.planted_c4.defuse_time = *value; }
    { const auto value = client->get("C_PlantedC4", "m_flDefuseCountDown"); if (!value) return std::nullopt; offsets.planted_c4.defuse_time_left = *value; }
    { const auto value = client->get("CBodyComponentSkeletonInstance", "m_skeletonInstance"); if (!value) return std::nullopt; offsets.model_state.skeleton_instance = *value; }
    offsets.network_velocity.x = 0x10;
    offsets.network_velocity.y = 0x18;
    offsets.network_velocity.z = 0x20;
    { const auto* type = client->get_class("CEntityIdentity"); if (type == nullptr) return std::nullopt; offsets.entity_identity.size = static_cast<std::uintptr_t>(type->size()); }
    { const auto value = physics->get("RnHull_t", "m_VertexPositions"); if (!value) return std::nullopt; offsets.hull.vertices = *value; }
    { const auto value = physics->get("RnHull_t", "m_Edges"); if (!value) return std::nullopt; offsets.hull.edges = *value; }
    { const auto value = physics->get("RnHull_t", "m_Faces"); if (!value) return std::nullopt; offsets.hull.faces = *value; }
    { const auto value = physics->get("RnHull_t", "m_nFlags"); if (!value) return std::nullopt; offsets.hull.flags = *value; }
    { const auto value = physics->get("RnMesh_t", "m_Vertices"); if (!value) return std::nullopt; offsets.mesh.vertices = *value; }
    { const auto value = physics->get("RnMesh_t", "m_Triangles"); if (!value) return std::nullopt; offsets.mesh.triangles = *value; }
    { const auto value = physics->get("RnMesh_t", "m_Materials"); if (!value) return std::nullopt; offsets.mesh.materials = *value; }
    { const auto value = physics->get("RnMesh_t", "m_nFlags"); if (!value) return std::nullopt; offsets.mesh.flags = *value; }
    return offsets;
}

} // namespace deadlocked::win32

#endif // _WIN32