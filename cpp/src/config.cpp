#include "deadlocked/config.hpp"

#include <array>

namespace deadlocked {

WeaponConfig WeaponConfig::enabled(const bool value) {
    WeaponConfig result;
    result.aimbot.enable_override = value;
    return result;
}

AimConfig::AimConfig() {
    global = WeaponConfig::enabled(true);
    constexpr std::array weapon_list{
        Weapon::none,
        Weapon::cz75, Weapon::desert_eagle, Weapon::dual_berettas, Weapon::five_seven,
        Weapon::glock, Weapon::p2000, Weapon::p250, Weapon::revolver, Weapon::tec9, Weapon::usp,
        Weapon::mac10, Weapon::mp5, Weapon::mp7, Weapon::mp9, Weapon::p90, Weapon::bizon, Weapon::ump45,
        Weapon::mag7, Weapon::nova, Weapon::sawed_off, Weapon::xm1014,
        Weapon::m249, Weapon::negev,
        Weapon::ak47, Weapon::aug, Weapon::famas, Weapon::galil, Weapon::m4a1s, Weapon::m4a4, Weapon::sg553,
        Weapon::awp, Weapon::g3sg1, Weapon::scar20, Weapon::ssg08,
        Weapon::knife_ct, Weapon::knife_t, Weapon::knife_bayonet, Weapon::knife_bowie,
        Weapon::knife_butterfly, Weapon::knife_classic, Weapon::knife_falchion,
        Weapon::knife_flip, Weapon::knife_gut, Weapon::knife_huntsman, Weapon::knife_karambit,
        Weapon::knife_kukri, Weapon::knife_m9_bayonet, Weapon::knife_navaja, Weapon::knife_nomad,
        Weapon::knife_paracord, Weapon::knife_shadow_daggers, Weapon::knife_skeleton,
        Weapon::knife_stiletto, Weapon::knife_survival, Weapon::knife_talon,
        Weapon::knife_ursus, Weapon::knife_gold,
        Weapon::flashbang, Weapon::he, Weapon::smoke, Weapon::molotov, Weapon::decoy, Weapon::incendiary,
        Weapon::taser, Weapon::c4, Weapon::healthshot
    };
    for (const auto weapon : weapon_list) {
        this->weapons.emplace(weapon, WeaponConfig{});
    }
}

const WeaponConfig& weapon_config(const AimConfig& config, const Weapon weapon) noexcept {
    const auto found = config.weapons.find(weapon);
    return found != config.weapons.end() ? found->second : config.global;
}

} // namespace deadlocked
