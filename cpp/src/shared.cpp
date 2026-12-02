#include "deadlocked/shared.hpp"

#include <cmath>
#include <limits>

namespace deadlocked {

BoneTransform BoneTransform::from_memory(const std::array<float, 8>& raw) noexcept {
    BoneTransform result;
    result.position = {raw[0], raw[1], raw[2]};

    float x = raw[4];
    float y = raw[5];
    float z = raw[6];
    float w = raw[7];
    const float norm = std::sqrt(x * x + y * y + z * z + w * w);
    if (norm > std::numeric_limits<float>::epsilon()) {
        x /= norm;
        y /= norm;
        z /= norm;
        w /= norm;
    } else {
        x = 0.0F;
        y = 0.0F;
        z = 0.0F;
        w = 1.0F;
    }

    const float x2 = x + x;
    const float y2 = y + y;
    const float z2 = z + z;
    const float xx = x * x2;
    const float xy = x * y2;
    const float xz = x * z2;
    const float yy = y * y2;
    const float yz = y * z2;
    const float zz = z * z2;
    const float wx = w * x2;
    const float wy = w * y2;
    const float wz = w * z2;

    result.matrix.values = {
        1.0F - (yy + zz), xy + wz, xz - wy, 0.0F,
        xy - wz, 1.0F - (xx + zz), yz + wx, 0.0F,
        xz + wy, yz - wx, 1.0F - (xx + yy), 0.0F,
        result.position.x, result.position.y, result.position.z, 1.0F
    };
    result.visibility = 1.0F;
    return result;
}

bool is_playing(const Team team) noexcept {
    return team == Team::terrorist || team == Team::counter_terrorist;
}

std::optional<Team> team_from_u8(const std::uint8_t value) noexcept {
    switch (value) {
    case 0: return Team::unassigned;
    case 1: return Team::spectator;
    case 2: return Team::terrorist;
    case 3: return Team::counter_terrorist;
    default: return std::nullopt;
    }
}

Weapon weapon_from_index(const std::uint16_t index) noexcept {
    switch (index) {
    case 1: return Weapon::desert_eagle;
    case 2: return Weapon::dual_berettas;
    case 3: return Weapon::five_seven;
    case 4: return Weapon::glock;
    case 7: return Weapon::ak47;
    case 8: return Weapon::aug;
    case 9: return Weapon::awp;
    case 10: return Weapon::famas;
    case 11: return Weapon::g3sg1;
    case 13: return Weapon::galil;
    case 14: return Weapon::m249;
    case 16: return Weapon::m4a4;
    case 17: return Weapon::mac10;
    case 19: return Weapon::p90;
    case 23: return Weapon::mp5;
    case 24: return Weapon::ump45;
    case 25: return Weapon::xm1014;
    case 26: return Weapon::bizon;
    case 27: return Weapon::mag7;
    case 28: return Weapon::negev;
    case 29: return Weapon::sawed_off;
    case 30: return Weapon::tec9;
    case 31: return Weapon::taser;
    case 32: return Weapon::p2000;
    case 33: return Weapon::mp7;
    case 34: return Weapon::mp9;
    case 35: return Weapon::nova;
    case 36: return Weapon::p250;
    case 38: return Weapon::scar20;
    case 39: return Weapon::sg553;
    case 40: return Weapon::ssg08;
    case 41: return Weapon::knife_gold;
    case 42: return Weapon::knife_ct;
    case 43: return Weapon::flashbang;
    case 44: return Weapon::he;
    case 45: return Weapon::smoke;
    case 46: return Weapon::molotov;
    case 47: return Weapon::decoy;
    case 48: return Weapon::incendiary;
    case 49: return Weapon::c4;
    case 57: return Weapon::healthshot;
    case 59: return Weapon::knife_t;
    case 60: return Weapon::m4a1s;
    case 61: return Weapon::usp;
    case 63: return Weapon::cz75;
    case 64: return Weapon::revolver;
    case 503: return Weapon::knife_classic;
    case 505: return Weapon::knife_flip;
    case 506: return Weapon::knife_gut;
    case 507: return Weapon::knife_karambit;
    case 508: return Weapon::knife_m9_bayonet;
    case 509: return Weapon::knife_huntsman;
    case 512: return Weapon::knife_falchion;
    case 514: return Weapon::knife_bowie;
    case 515: return Weapon::knife_butterfly;
    case 516: return Weapon::knife_shadow_daggers;
    case 517: return Weapon::knife_paracord;
    case 518: return Weapon::knife_survival;
    case 519: return Weapon::knife_ursus;
    case 520: return Weapon::knife_navaja;
    case 521: return Weapon::knife_nomad;
    case 522: return Weapon::knife_stiletto;
    case 523: return Weapon::knife_talon;
    case 524: return Weapon::knife_skeleton;
    default: return Weapon::none;
    }
}

WeaponClass weapon_class(const Weapon weapon) noexcept {
    switch (weapon) {
    case Weapon::cz75: case Weapon::desert_eagle: case Weapon::dual_berettas:
    case Weapon::five_seven: case Weapon::glock: case Weapon::p2000:
    case Weapon::p250: case Weapon::revolver: case Weapon::tec9: case Weapon::usp:
        return WeaponClass::pistol;

    case Weapon::mac10: case Weapon::mp5: case Weapon::mp7: case Weapon::mp9:
    case Weapon::p90: case Weapon::bizon: case Weapon::ump45:
        return WeaponClass::smg;

    case Weapon::mag7: case Weapon::nova: case Weapon::sawed_off: case Weapon::xm1014:
        return WeaponClass::shotgun;

    case Weapon::m249: case Weapon::negev:
        return WeaponClass::heavy;

    case Weapon::ak47: case Weapon::aug: case Weapon::famas: case Weapon::galil:
    case Weapon::m4a1s: case Weapon::m4a4: case Weapon::sg553:
        return WeaponClass::rifle;

    case Weapon::awp: case Weapon::g3sg1: case Weapon::scar20: case Weapon::ssg08:
        return WeaponClass::sniper;

    case Weapon::knife_ct: case Weapon::knife_t: case Weapon::knife_bayonet:
    case Weapon::knife_bowie: case Weapon::knife_butterfly: case Weapon::knife_classic:
    case Weapon::knife_falchion: case Weapon::knife_flip: case Weapon::knife_gut:
    case Weapon::knife_huntsman: case Weapon::knife_karambit: case Weapon::knife_kukri:
    case Weapon::knife_m9_bayonet: case Weapon::knife_navaja: case Weapon::knife_nomad:
    case Weapon::knife_paracord: case Weapon::knife_shadow_daggers: case Weapon::knife_skeleton:
    case Weapon::knife_stiletto: case Weapon::knife_survival: case Weapon::knife_talon:
    case Weapon::knife_ursus: case Weapon::knife_gold:
        return WeaponClass::knife;

    case Weapon::flashbang: case Weapon::he: case Weapon::smoke:
    case Weapon::molotov: case Weapon::decoy: case Weapon::incendiary:
        return WeaponClass::grenade;

    case Weapon::taser: case Weapon::c4: case Weapon::healthshot:
        return WeaponClass::utility;

    case Weapon::none:
    default:
        return WeaponClass::unknown;
    }
}

const char* weapon_name(const Weapon weapon) noexcept {
    switch (weapon) {
    case Weapon::none: return "?";
    case Weapon::cz75: return "CZ75-Auto";
    case Weapon::desert_eagle: return "Desert Eagle";
    case Weapon::dual_berettas: return "Dual Berettas";
    case Weapon::five_seven: return "Five-SeveN";
    case Weapon::glock: return "Glock-18";
    case Weapon::p2000: return "P2000";
    case Weapon::p250: return "P250";
    case Weapon::revolver: return "R8 Revolver";
    case Weapon::tec9: return "Tec-9";
    case Weapon::usp: return "USP-S";
    case Weapon::mac10: return "MAC-10";
    case Weapon::mp5: return "MP5-SD";
    case Weapon::mp7: return "MP7";
    case Weapon::mp9: return "MP9";
    case Weapon::p90: return "P90";
    case Weapon::bizon: return "PP-Bizon";
    case Weapon::ump45: return "UMP-45";
    case Weapon::mag7: return "Mag-7";
    case Weapon::nova: return "Nova";
    case Weapon::sawed_off: return "Sawed-Off";
    case Weapon::xm1014: return "XM1014";
    case Weapon::m249: return "M249";
    case Weapon::negev: return "Negev";
    case Weapon::ak47: return "AK-47";
    case Weapon::aug: return "AUG";
    case Weapon::famas: return "FAMAS";
    case Weapon::galil: return "Galil AR";
    case Weapon::m4a1s: return "M4A1-S";
    case Weapon::m4a4: return "M4A4";
    case Weapon::sg553: return "SG 553";
    case Weapon::awp: return "AWP";
    case Weapon::g3sg1: return "G3SG1";
    case Weapon::scar20: return "SCAR-20";
    case Weapon::ssg08: return "SSG 08";
    case Weapon::knife_ct: case Weapon::knife_t: return "Knife";
    case Weapon::knife_bayonet: return "Bayonet";
    case Weapon::knife_bowie: return "Bowie Knife";
    case Weapon::knife_butterfly: return "Butterfly Knife";
    case Weapon::knife_classic: return "Classic Knife";
    case Weapon::knife_falchion: return "Falchion Knife";
    case Weapon::knife_flip: return "Flip Knife";
    case Weapon::knife_gut: return "Gut Knife";
    case Weapon::knife_huntsman: return "Huntsman Knife";
    case Weapon::knife_karambit: return "Karambit";
    case Weapon::knife_kukri: return "Kukri Knife";
    case Weapon::knife_m9_bayonet: return "M9 Bayonet";
    case Weapon::knife_navaja: return "Navaja Knife";
    case Weapon::knife_nomad: return "Nomad Knife";
    case Weapon::knife_paracord: return "Paracord Knife";
    case Weapon::knife_shadow_daggers: return "Shadow Daggers";
    case Weapon::knife_skeleton: return "Skeleton Knife";
    case Weapon::knife_stiletto: return "Stiletto Knife";
    case Weapon::knife_survival: return "Survival Knife";
    case Weapon::knife_talon: return "Talon Knife";
    case Weapon::knife_ursus: return "Ursus Knife";
    case Weapon::knife_gold: return "Gold Knife";
    case Weapon::flashbang: return "Flashbang";
    case Weapon::he: return "HE Grenade";
    case Weapon::smoke: return "Smoke Grenade";
    case Weapon::molotov: return "Molotov";
    case Weapon::decoy: return "Decoy Grenade";
    case Weapon::incendiary: return "Incendiary Grenade";
    case Weapon::taser: return "Zeus x27";
    case Weapon::c4: return "C4";
    case Weapon::healthshot: return "Healthshot";
    }
    return "?";
}

char32_t weapon_icon(const Weapon weapon) noexcept {
    switch (weapon) {
    case Weapon::none: return U'?';
    case Weapon::cz75: return 0xE02B;
    case Weapon::desert_eagle: return 0xE04A;
    case Weapon::dual_berettas: return 0xE056;
    case Weapon::five_seven: return 0xE03A;
    case Weapon::glock: return 0xE023;
    case Weapon::p2000: return 0xE05A;
    case Weapon::p250: return 0xE04F;
    case Weapon::revolver: return 0xE003;
    case Weapon::tec9: return 0xE00E;
    case Weapon::usp: return 0xE037;
    case Weapon::mac10: return 0xE049;
    case Weapon::mp5: return 0xE039;
    case Weapon::mp7: return 0xE047;
    case Weapon::mp9: return 0xE040;
    case Weapon::p90: return 0xE035;
    case Weapon::bizon: return 0xE00C;
    case Weapon::ump45: return 0xE01F;
    case Weapon::mag7: return 0xE032;
    case Weapon::nova: return 0xE02D;
    case Weapon::sawed_off: return 0xE031;
    case Weapon::xm1014: return 0xE01D;
    case Weapon::m249: return 0xE055;
    case Weapon::negev: return 0xE019;
    case Weapon::ak47: return 0xE008;
    case Weapon::aug: return 0xE060;
    case Weapon::famas: return 0xE025;
    case Weapon::galil: return 0xE000;
    case Weapon::m4a1s: return 0xE015;
    case Weapon::m4a4: return 0xE042;
    case Weapon::sg553: return 0xE00D;
    case Weapon::awp: return 0xE007;
    case Weapon::g3sg1: return 0xE04B;
    case Weapon::scar20: return 0xE009;
    case Weapon::ssg08: return 0xE03E;
    case Weapon::knife_ct: return 0xE050;
    case Weapon::knife_t: return 0xE05B;
    case Weapon::knife_bayonet: return 0xE014;
    case Weapon::knife_bowie: return 0xE052;
    case Weapon::knife_butterfly: return 0xE026;
    case Weapon::knife_classic: return 0xE04C;
    case Weapon::knife_falchion: return 0xE013;
    case Weapon::knife_flip: return 0xE01C;
    case Weapon::knife_gut: return 0xE041;
    case Weapon::knife_huntsman: return 0xE010;
    case Weapon::knife_karambit: return 0xE048;
    case Weapon::knife_kukri: return 0xE02F;
    case Weapon::knife_m9_bayonet: return 0xE030;
    case Weapon::knife_navaja: return 0xE011;
    case Weapon::knife_nomad: return 0xE058;
    case Weapon::knife_paracord: return 0xE05D;
    case Weapon::knife_shadow_daggers: return 0xE046;
    case Weapon::knife_skeleton: return 0xE005;
    case Weapon::knife_stiletto: return 0xE054;
    case Weapon::knife_survival: return 0xE002;
    case Weapon::knife_talon: return 0xE004;
    case Weapon::knife_ursus: return 0xE03C;
    case Weapon::knife_gold: return 0xE044;
    case Weapon::flashbang: return 0xE05E;
    case Weapon::he: return 0xE00B;
    case Weapon::smoke: return 0xE02E;
    case Weapon::molotov: return 0xE024;
    case Weapon::decoy: return 0xE028;
    case Weapon::incendiary: return 0xE01A;
    case Weapon::taser: return 0xE021;
    case Weapon::c4: return 0xE01E;
    case Weapon::healthshot: return 0xE01B;
    }
    return U'?';
}

} // namespace deadlocked
