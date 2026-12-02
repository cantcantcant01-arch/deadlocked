pub mod cs2 {
    use shared::Weapon;

    #[cfg(target_os = "linux")]
    pub const PROCESS_NAME: &str = "cs2";
    #[cfg(windows)]
    pub const PROCESS_NAME: &str = "cs2.exe";

    #[cfg(target_os = "linux")]
    pub const CLIENT_LIB: &str = "libclient.so";
    #[cfg(windows)]
    pub const CLIENT_LIB: &str = "client.dll";
    #[cfg(target_os = "linux")]
    pub const ENGINE_LIB: &str = "libengine2.so";
    #[cfg(windows)]
    pub const ENGINE_LIB: &str = "engine2.dll";
    #[cfg(target_os = "linux")]
    pub const TIER0_LIB: &str = "libtier0.so";
    #[cfg(windows)]
    pub const TIER0_LIB: &str = "tier0.dll";
    #[cfg(target_os = "linux")]
    pub const INPUT_LIB: &str = "libinputsystem.so";
    #[cfg(windows)]
    pub const INPUT_LIB: &str = "inputsystem.dll";
    #[cfg(target_os = "linux")]
    pub const SDL_LIB: &str = "libSDL3.so.0";
    #[cfg(windows)]
    pub const SDL_LIB: &str = "SDL3.dll";
    #[cfg(target_os = "linux")]
    pub const SCHEMA_LIB: &str = "libschemasystem.so";
    #[cfg(windows)]
    pub const SCHEMA_LIB: &str = "schemasystem.dll";
    #[cfg(target_os = "linux")]
    pub const PHYSICS_LIB: &str = "libvphysics2.so";
    #[cfg(windows)]
    pub const PHYSICS_LIB: &str = "vphysics2.dll";

    pub const LIBS: [&str; 7] = [
        CLIENT_LIB,
        ENGINE_LIB,
        TIER0_LIB,
        INPUT_LIB,
        SDL_LIB,
        SCHEMA_LIB,
        PHYSICS_LIB,
    ];

    pub const DEFAULT_FOV: u32 = 90;

    pub const MESH_SKELETON_BONE_COUNT: usize = 96;

    pub const SOUND_ESP_FOOTSTEP_DIAMETER_DEFAULT: f32 = 2000.0;
    pub const SOUND_ESP_GUNSHOT_DIAMETER_DEFAULT: f32 = 3000.0;
    pub const SOUND_ESP_WEAPON_DIAMETER_DEFAULT: f32 = 1000.0;

    pub const GRENADES: &[Weapon] = &[
        Weapon::Decoy,
        Weapon::Flashbang,
        Weapon::HE,
        Weapon::Incendiary,
        Weapon::Molotov,
        Weapon::Smoke,
    ];

    pub mod class {
        pub const PLAYER_CONTROLLER: &str = "19CCSPlayerController";

        pub const PLANTED_C4: &str = "11C_PlantedC4";
        pub const INFERNO: &str = "9C_Inferno";
        pub const SMOKE: &str = "24C_SmokeGrenadeProjectile";
        pub const MOLOTOV: &str = "19C_MolotovProjectile";
        pub const FLASHBANG: &str = "21C_FlashbangProjectile";
        pub const HE_GRENADE: &str = "21C_HEGrenadeProjectile";
        pub const DECOY: &str = "17C_DecoyProjectile";

        pub const CHICKEN: &str = "9C_Chicken";
    }
}

pub mod elf {
    pub const PROGRAM_HEADER_OFFSET: usize = 0x20;
    pub const PROGRAM_HEADER_ENTRY_SIZE: usize = 0x36;
    pub const PROGRAM_HEADER_NUM_ENTRIES: usize = 0x38;

    pub const SECTION_HEADER_OFFSET: usize = 0x28;
    pub const SECTION_HEADER_ENTRY_SIZE: usize = 0x3A;
    pub const SECTION_HEADER_NUM_ENTRIES: usize = 0x3C;

    pub const DYNAMIC_SECTION_PHT_TYPE: usize = 0x02;
}

pub const GRENADE_FILE_NAME: &str = "grenades.json";
