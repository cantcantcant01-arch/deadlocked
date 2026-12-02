#include "deadlocked/shared.hpp"

#include <iostream>

int main() {
    using namespace deadlocked;

    std::cout << "Deadlocked C++ port - shared-core milestone\n";
    std::cout << "Protocol version: " << protocol_version << '\n';
    std::cout << "Example weapon mapping: " << weapon_name(weapon_from_index(7)) << '\n';
    std::cout << "This is a development build, not a working CS2 client yet.\n";
    return 0;
}
