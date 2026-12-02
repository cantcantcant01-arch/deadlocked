#pragma once

#if defined(_WIN32)

#include "deadlocked/windows_process.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace deadlocked::win32 {

class Class final {
public:
    [[nodiscard]] static Class from_memory(const Process& process, std::uintptr_t address);
    [[nodiscard]] std::optional<std::size_t> get(std::string_view field) const;
    [[nodiscard]] std::int32_t size() const noexcept { return size_; }
    [[nodiscard]] const std::string& name() const noexcept { return name_; }

private:
    std::string name_;
    std::unordered_map<std::string, std::size_t> fields_;
    std::int32_t size_{};
};

class ModuleScope final {
public:
    [[nodiscard]] static ModuleScope from_memory(const Process& process, std::uintptr_t address);
    [[nodiscard]] std::optional<std::size_t> get(std::string_view class_name, std::string_view field) const;
    [[nodiscard]] const Class* get_class(std::string_view class_name) const;
    [[nodiscard]] const std::string& name() const noexcept { return name_; }

private:
    std::string name_;
    std::unordered_map<std::string, Class> classes_;
};

class Schema final {
public:
    [[nodiscard]] static std::optional<Schema> create(const Process& process, std::uintptr_t schema_module);
    [[nodiscard]] const ModuleScope* get_library(std::string_view library) const;
    [[nodiscard]] std::optional<std::size_t> get(
        std::string_view library,
        std::string_view class_name,
        std::string_view field
    ) const;

private:
    std::unordered_map<std::string, ModuleScope> scopes_;
};

} // namespace deadlocked::win32

#endif // _WIN32
