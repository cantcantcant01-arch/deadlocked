#pragma once

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <limits>
#include <utility>
#include <vector>

namespace deadlocked::win32 {

struct WindowBounds {
    int x{};
    int y{};
    int width{};
    int height{};
};

class Process final {
public:
    Process() noexcept = default;
    explicit Process(std::uint32_t process_id, bool read_only = false);
    ~Process();

    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;
    Process(Process&& other) noexcept;
    Process& operator=(Process&& other) noexcept;

    [[nodiscard]] static std::optional<std::uint32_t> find_process_id(std::wstring_view executable);
    [[nodiscard]] static std::optional<Process> open(std::wstring_view executable, bool read_only = false);

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] std::uint32_t pid() const noexcept { return pid_; }
    [[nodiscard]] const std::wstring& error() const noexcept { return error_; }

    [[nodiscard]] std::vector<std::byte> read_bytes(std::uintptr_t address, std::size_t length) const;
    [[nodiscard]] std::string read_string(std::uintptr_t address, std::size_t maximum_length = 1024) const;

    template <typename T>
        requires std::is_trivially_copyable_v<T>
    [[nodiscard]] std::vector<T> read_typed_vector(
        std::uintptr_t address, std::size_t stride, std::size_t count
    ) const {
        if (stride < sizeof(T) || count == 0 ||
            count > std::numeric_limits<std::size_t>::max() / stride) {
            return {};
        }

        const auto bytes = read_bytes(address, stride * count);
        const auto available = bytes.size() / stride;
        std::vector<T> result(available);
        for (std::size_t i = 0; i < available; ++i) {
            std::memcpy(&result[i], bytes.data() + i * stride, sizeof(T));
        }
        return result;
    }

    template <typename T>
        requires std::is_trivially_copyable_v<T>
    [[nodiscard]] std::optional<T> try_read(std::uintptr_t address) const {
        if (address == 0 ||
            sizeof(T) - 1 > std::numeric_limits<std::uintptr_t>::max() - address) {
            return std::nullopt;
        }

        const auto bytes = read_bytes(address, sizeof(T));
        if (bytes.size() != sizeof(T)) return std::nullopt;

        T value{};
        std::memcpy(&value, bytes.data(), sizeof(T));
        return value;
    }

    template <typename T>
        requires std::is_trivially_copyable_v<T>
    [[nodiscard]] T read(std::uintptr_t address) const {
        return try_read<T>(address).value_or(T{});
    }

    template <typename T>
        requires std::is_trivially_copyable_v<T>
    [[nodiscard]] bool write(std::uintptr_t address, const T& value) const {
#ifdef DEADLOCKED_READ_ONLY
        (void)address;
        (void)value;
        return false;
#else
        if (handle_ == nullptr) return false;
        SIZE_T written = 0;
        return WriteProcessMemory(
            handle_,
            reinterpret_cast<void*>(address),
            &value,
            sizeof(T),
            &written
        ) != FALSE && written == sizeof(T);
#endif
    }

    [[nodiscard]] std::optional<std::uintptr_t> module_base(std::wstring_view module_name) const;
    [[nodiscard]] std::size_t module_size(std::uintptr_t module_base) const;
    [[nodiscard]] std::vector<std::byte> dump_module(std::uintptr_t module_base) const;
    [[nodiscard]] std::optional<std::uintptr_t> scan(std::string_view pattern, std::uintptr_t module_base) const;
    [[nodiscard]] std::uintptr_t relative_address(
        std::uintptr_t instruction,
        std::size_t displacement_offset,
        std::size_t instruction_size
    ) const;
    [[nodiscard]] std::optional<std::uintptr_t> module_export(
        std::uintptr_t module_base,
        std::string_view export_name
    ) const;
    [[nodiscard]] std::optional<std::uintptr_t> interface_offset(
        std::uintptr_t module_base,
        std::string_view interface_name
    ) const;
    [[nodiscard]] std::optional<std::uintptr_t> find_convar(
        std::uintptr_t convar_interface,
        std::string_view convar_name
    ) const;
    [[nodiscard]] std::uintptr_t interface_function(
        std::uintptr_t interface_address,
        std::size_t index
    ) const;
    [[nodiscard]] std::optional<WindowBounds> window_bounds() const;

private:
    void close() noexcept;

    std::uint32_t pid_{};
    HANDLE handle_{};
    std::wstring error_;
};

} // namespace deadlocked::win32

#endif // _WIN32
