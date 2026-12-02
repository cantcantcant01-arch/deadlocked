#include "deadlocked/schema.hpp"

#if defined(_WIN32)

#include "deadlocked/constants.hpp"

#include <algorithm>
#include <limits>
#include <unordered_set>
#include <utility>

namespace deadlocked::win32 {
namespace {

constexpr std::uintptr_t maximum_user_address = 0x00007FFFFFFFFFFFULL;
constexpr std::size_t maximum_class_size = 16U * 1024U * 1024U;
constexpr std::size_t maximum_field_count = 20000;
constexpr std::size_t schema_field_stride = 0x20;

bool valid_user_pointer(const std::uintptr_t address) noexcept {
    return address >= 0x10000 && address <= maximum_user_address;
}

bool valid_address_range(
    const std::uintptr_t base,
    const std::uintptr_t offset,
    const std::size_t length
) noexcept {
    if (!valid_user_pointer(base) || length == 0 ||
        offset > maximum_user_address - base) {
        return false;
    }

    const auto start = base + offset;
    return start <= maximum_user_address &&
        length - 1 <= maximum_user_address - start;
}

template <typename T>
std::optional<T> read_at(
    const Process& process,
    const std::uintptr_t base,
    const std::uintptr_t offset
) {
    if (!valid_address_range(base, offset, sizeof(T))) return std::nullopt;
    return process.try_read<T>(base + offset);
}

std::string read_schema_name(const Process& process, const std::uintptr_t address) {
    if (!valid_user_pointer(address)) return {};
    return process.read_string(address, 256);
}

void insert_class(
    const Process& process,
    std::unordered_map<std::string, Class>& classes,
    const std::uintptr_t data
) {
    if (!valid_user_pointer(data)) return;

    auto entry = Class::from_memory(process, data);
    if (!entry.name().empty()) {
        const auto class_name = entry.name();
        classes.insert_or_assign(class_name, std::move(entry));
    }
}

} // namespace

Class Class::from_memory(const Process& process, const std::uintptr_t address) {
    Class result;
    if (!valid_user_pointer(address)) return result;

    const auto name_address = read_at<std::uintptr_t>(process, address, 0x08);
    const auto field_count = read_at<std::int16_t>(process, address, 0x24);
    const auto class_size = read_at<std::int32_t>(process, address, 0x20);
    if (!name_address || !valid_user_pointer(*name_address) ||
        !field_count || *field_count < 0 ||
        static_cast<std::size_t>(*field_count) > maximum_field_count ||
        !class_size || *class_size <= 0 ||
        static_cast<std::size_t>(*class_size) > maximum_class_size) {
        return result;
    }

    result.name_ = read_schema_name(process, *name_address);
    result.size_ = *class_size;
    if (result.name_.empty() || *field_count == 0) return result;

    const auto fields_vector = read_at<std::uintptr_t>(process, address, 0x30);
    if (!fields_vector || !valid_user_pointer(*fields_vector)) return result;

    const auto field_bytes = static_cast<std::size_t>(*field_count) * schema_field_stride;
    if (!valid_address_range(*fields_vector, 0, field_bytes)) return result;

    for (std::int32_t i = 0; i < *field_count; ++i) {
        const auto field_offset = static_cast<std::uintptr_t>(i) * schema_field_stride;
        const auto field_address = *fields_vector + field_offset;

        const auto field_name_address = read_at<std::uintptr_t>(
            process, field_address, 0x00
        );
        const auto offset = read_at<std::int32_t>(process, field_address, 0x10);
        if (!field_name_address || !valid_user_pointer(*field_name_address) ||
            !offset || *offset < 0 ||
            static_cast<std::size_t>(*offset) >= static_cast<std::size_t>(*class_size)) {
            continue;
        }

        const auto field_name = read_schema_name(process, *field_name_address);
        if (field_name.empty()) continue;
        result.fields_.insert_or_assign(field_name, static_cast<std::size_t>(*offset));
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
    if (!valid_user_pointer(address)) return result;

    result.name_ = read_schema_name(
        process, read_at<std::uintptr_t>(process, address, 0x08).value_or(0)
    );
    if (result.name_.empty() || !valid_address_range(address, 0x560, 0x60 + 256 * 0x18)) {
        return result;
    }

    const auto class_hash = address + 0x560;
    std::unordered_set<std::uintptr_t> visited_nodes;

    for (std::size_t bucket = 0; bucket < 256; ++bucket) {
        const auto bucket_address = class_hash + 0x60 + bucket * 0x18;
        for (const std::uintptr_t head_offset : {0x08U, 0x10U}) {
            auto node = read_at<std::uintptr_t>(process, bucket_address, head_offset)
                .value_or(0);
            std::size_t steps = 0;
            while (valid_user_pointer(node) &&
                   visited_nodes.insert(node).second &&
                   steps < 0x10000) {
                ++steps;
                const auto data = read_at<std::uintptr_t>(process, node, 0x10)
                    .value_or(0);
                insert_class(process, result.classes_, data);
                node = read_at<std::uintptr_t>(process, node, 0x08).value_or(0);
            }
        }
    }

    auto free_node = read_at<std::uintptr_t>(process, class_hash, 0x20).value_or(0);
    const auto peak_allocated = read_at<std::int32_t>(process, class_hash, 0x10)
        .value_or(0);
    const auto free_limit = static_cast<std::size_t>(
        std::clamp(peak_allocated, 0, 0x10000)
    );
    std::unordered_set<std::uintptr_t> visited_free;

    for (std::size_t i = 0; i < free_limit; ++i) {
        if (!valid_user_pointer(free_node) ||
            !visited_free.insert(free_node).second) {
            break;
        }
        const auto data = read_at<std::uintptr_t>(process, free_node, 0x10)
            .value_or(0);
        if (valid_user_pointer(data)) insert_class(process, result.classes_, data);
        free_node = read_at<std::uintptr_t>(process, free_node, 0x00).value_or(0);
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
    if (!valid_user_pointer(schema_module)) return std::nullopt;

    constexpr std::string_view signature = "4C 8D 35 ? ? ? ? 0F 28 45";
    const auto match = process.scan(signature, schema_module);
    if (!match || !valid_user_pointer(*match)) return std::nullopt;

    const auto schema_system = process.relative_address(*match, 0x03, 0x07);
    if (!valid_user_pointer(schema_system)) return std::nullopt;

    const auto registration_count = read_at<std::int32_t>(
        process, schema_system, 0x280
    ).value_or(0);
    const auto scope_count = read_at<std::int32_t>(
        process, schema_system, 0x190
    ).value_or(0);
    const auto scope_vector = read_at<std::uintptr_t>(
        process, schema_system, 0x198
    ).value_or(0);

    if (registration_count < 1 || registration_count > 1000000 ||
        scope_count < 1 || scope_count > 512 ||
        !valid_user_pointer(scope_vector)) {
        return std::nullopt;
    }

    Schema result;
    for (std::int32_t i = 0; i < scope_count; ++i) {
        const auto slot_offset = static_cast<std::uintptr_t>(i) *
            sizeof(std::uintptr_t);
        const auto scope_address = read_at<std::uintptr_t>(
            process, scope_vector, slot_offset
        ).value_or(0);
        if (!valid_user_pointer(scope_address)) continue;

        auto scope = ModuleScope::from_memory(process, scope_address);
        if (!scope.name().empty()) {
            const auto scope_name = scope.name();
            result.scopes_.insert_or_assign(scope_name, std::move(scope));
        }
    }

    if (result.scopes_.empty()) return std::nullopt;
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
