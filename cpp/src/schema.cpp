#include "deadlocked/schema.hpp"

#if defined(_WIN32)

#include "deadlocked/constants.hpp"

#include <algorithm>
#include <unordered_set>
#include <utility>

namespace deadlocked::win32 {
namespace {

void insert_class(const Process& process, std::unordered_map<std::string, Class>& classes,
                  const std::uintptr_t data) {
    if (data == 0) return;
    auto entry = Class::from_memory(process, data);
    if (!entry.name().empty()) {
        const auto class_name = entry.name();
        classes.insert_or_assign(class_name, std::move(entry));
    }
}

} // namespace

Class Class::from_memory(const Process& process, const std::uintptr_t address) {
    Class result;
    if (address == 0) return result;

    const auto name_address = process.read<std::uintptr_t>(address + 0x08);
    result.name_ = process.read_string(name_address);
    const auto field_count = process.read<std::int16_t>(address + 0x24);
    result.size_ = process.read<std::int32_t>(address + 0x20);
    if (field_count < 0 || field_count > 20000) return result;

    const auto fields_vector = process.read<std::uintptr_t>(address + 0x30);
    if (fields_vector == 0) return result;

    for (std::int32_t i = 0; i < field_count; ++i) {
        const auto field_address = fields_vector + static_cast<std::uintptr_t>(0x20 * i);
        const auto field_name_address = process.read<std::uintptr_t>(field_address);
        const auto field_name = process.read_string(field_name_address);
        if (field_name.empty()) continue;
        const auto offset = process.read<std::int32_t>(field_address + 0x10);
        result.fields_.insert_or_assign(field_name, static_cast<std::size_t>(offset));
    }
    return result;
}

std::optional<std::size_t> Class::get(const std::string_view field) const {
    const auto found = fields_.find(std::string(field));
    if (found == fields_.end()) return std::nullopt;
    return found->second;
}

ModuleScope ModuleScope::from_memory(const Process& process, const std::uintptr_t address) {
    ModuleScope result;
    if (address == 0) return result;

    result.name_ = process.read_string(address + 0x08);
    const auto class_hash = address + 0x560;
    std::unordered_set<std::uintptr_t> visited_nodes;

    for (std::size_t bucket = 0; bucket < 256; ++bucket) {
        const auto bucket_address = class_hash + 0x60 + bucket * 0x18;
        for (const std::uintptr_t head_offset : {0x08U, 0x10U}) {
            auto node = process.read<std::uintptr_t>(bucket_address + head_offset);
            std::size_t steps = 0;
            while (node != 0 && visited_nodes.insert(node).second && steps < 0x10000) {
                ++steps;
                const auto data = process.read<std::uintptr_t>(node + 0x10);
                insert_class(process, result.classes_, data);
                node = process.read<std::uintptr_t>(node + 0x08);
            }
        }
    }

    auto free_node = process.read<std::uintptr_t>(class_hash + 0x20);
    const auto peak_allocated = process.read<std::int32_t>(class_hash + 0x10);
    const auto free_limit = static_cast<std::size_t>(std::clamp(peak_allocated, 0, 0x10000));
    std::unordered_set<std::uintptr_t> visited_free;

    for (std::size_t i = 0; i < free_limit; ++i) {
        if (free_node == 0 || !visited_free.insert(free_node).second) break;
        const auto data = process.read<std::uintptr_t>(free_node + 0x10);
        if (data != 0) insert_class(process, result.classes_, data);
        free_node = process.read<std::uintptr_t>(free_node);
    }
    return result;
}

std::optional<std::size_t> ModuleScope::get(
    const std::string_view class_name,
    const std::string_view field
) const {
    const auto* entry = get_class(class_name);
    if (entry == nullptr) return std::nullopt;
    return entry->get(field);
}

const Class* ModuleScope::get_class(const std::string_view class_name) const {
    const auto found = classes_.find(std::string(class_name));
    return found == classes_.end() ? nullptr : &found->second;
}

std::optional<Schema> Schema::create(
    const Process& process,
    const std::uintptr_t schema_module
) {
    constexpr std::string_view signature = "4C 8D 35 ? ? ? ? 0F 28 45";
    const auto match = process.scan(signature, schema_module);
    if (!match) return std::nullopt;

    const auto schema_system = process.relative_address(*match, 0x03, 0x07);
    const auto registration_count = process.read<std::int32_t>(schema_system + 0x280);
    const auto scope_count = process.read<std::int32_t>(schema_system + 0x190);
    const auto scope_vector = process.read<std::uintptr_t>(schema_system + 0x198);

    if (registration_count < 1 || registration_count > 1000000 ||
        scope_count < 1 || scope_count > 512 || scope_vector == 0) {
        return std::nullopt;
    }

    Schema result;
    for (std::int32_t i = 0; i < scope_count; ++i) {
        const auto scope_address = process.read<std::uintptr_t>(
            scope_vector + static_cast<std::uintptr_t>(i) * sizeof(std::uintptr_t)
        );
        if (scope_address == 0) continue;
        auto scope = ModuleScope::from_memory(process, scope_address);
        if (!scope.name().empty()) {
            const auto scope_name = scope.name();
            result.scopes_.insert_or_assign(scope_name, std::move(scope));
        }
    }
    return result;
}

const ModuleScope* Schema::get_library(const std::string_view library) const {
    const auto found = scopes_.find(std::string(library));
    return found == scopes_.end() ? nullptr : &found->second;
}

std::optional<std::size_t> Schema::get(
    const std::string_view library,
    const std::string_view class_name,
    const std::string_view field
) const {
    const auto* scope = get_library(library);
    if (scope == nullptr) return std::nullopt;
    return scope->get(class_name, field);
}

} // namespace deadlocked::win32

#endif // _WIN32
