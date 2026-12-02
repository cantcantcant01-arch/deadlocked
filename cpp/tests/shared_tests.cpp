#include "deadlocked/shared.hpp"

#include <cassert>
#include <string_view>

int main() {
    using namespace deadlocked;

    assert(is_playing(Team::terrorist));
    assert(is_playing(Team::counter_terrorist));
    assert(!is_playing(Team::spectator));
    assert(team_from_u8(2).value() == Team::terrorist);
    assert(!team_from_u8(9).has_value());

    assert(weapon_from_index(7) == Weapon::ak47);
    assert(weapon_from_index(9) == Weapon::awp);
    assert(weapon_from_index(507) == Weapon::knife_karambit);
    assert(weapon_from_index(65535) == Weapon::none);

    assert(weapon_class(Weapon::awp) == WeaponClass::sniper);
    assert(weapon_class(Weapon::ak47) == WeaponClass::rifle);
    assert(weapon_class(Weapon::flashbang) == WeaponClass::grenade);
    assert(weapon_class(Weapon::taser) == WeaponClass::utility);
    assert(std::string_view(weapon_name(Weapon::desert_eagle)) == "Desert Eagle");
    assert(weapon_icon(Weapon::ak47) == 0xE008);

    assert(bone_connections.size() == 18);
    assert(chicken_bone_connections.size() == 22);

    Data data{};
    assert(data.window_size.x == 1.0F);
    assert(data.weapon == Weapon::none);
    return 0;
}
