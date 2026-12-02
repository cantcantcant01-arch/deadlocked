#include "deadlocked/windows_process.hpp"

#if defined(_WIN32)

#include <algorithm>
#include <cctype>
#include <cstring>
#include <limits>
#include <sstream>
#include <unordered_set>

#include <TlHelp32.h>

namespace deadlocked::win32 {
namespace {

std::wstring widen_ascii(std::string_view value) {
    return std::wstring(value.begin(), value.end());
}

struct WindowSearch {
    DWORD pid{};
    std::int64_t largest_area{};
    std::optional<WindowBounds> result;
};

BOOL CALLBACK visit_window(HWND window, LPARAM parameter) {
    auto* search = reinterpret_cast<WindowSearch*>(parameter);
    DWORD owner_pid = 0;
    GetWindowThreadProcessId(window, &owner_pid);
    if (owner_pid != search->pid || IsWindowVisible(window) == FALSE) return TRUE;

    RECT client{};
    if (GetClientRect(window, &client) == FALSE) return TRUE;

    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return TRUE;

    POINT origin{client.left, client.top};
    if (ClientToScreen(window, &origin) == FALSE) return TRUE;

    const auto area = static_cast<std::int64_t>(width) * static_cast<std::int64_t>(height);
    if (area > search->largest_area) {
        search->largest_area = area;
        search->result = WindowBounds{origin.x, origin.y, width, height};
    }
    return TRUE;
}

std::optional<std::pair<std::vector<std::uint8_t>, std::vector<std::uint8_t>>>
parse_pattern(std::string_view pattern) {
    std::istringstream stream{std::string(pattern)};
    std::string token;
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint8_t> mask;

    while (stream >> token) {
        if (token == "?" || token == "??") {
            bytes.push_back(0);
            mask.push_back(0);
            continue;
        }
        if (token.size() != 2) return std::nullopt;
        try {
            const auto parsed = std::stoul(token, nullptr, 16);
            if (parsed > 0xFF) return std::nullopt;
            bytes.push_back(static_cast<std::uint8_t>(parsed));
            mask.push_back(0xFF);
        } catch (...) {
            return std::nullopt;
        }
    }

    if (bytes.empty() || bytes.size() != mask.size()) return std::nullopt;
    return std::pair{std::move(bytes), std::move(mask)};
}

std::optional<std::size_t> scan_normal(
    const std::vector<std::uint8_t>& bytes,
    const std::vector<std::uint8_t>& mask,
    const std::vector<std::byte>& memory
) {
    if (bytes.empty() || bytes.size() != mask.size() || memory.size() < bytes.size()) {
        return std::nullopt;
    }

    const auto last_start = memory.size() - bytes.size();
    for (std::size_t start = 0; start <= last_start; ++start) {
        bool matches = true;
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            if (mask[i] != 0 && std::to_integer<std::uint8_t>(memory[start + i]) != bytes[i]) {
                matches = false;
                break;
            }
        }
        if (matches) return start;
    }
    return std::nullopt;
}

} // namespace

Process::Process(const std::uint32_t process_id, const bool read_only) : pid_(process_id) {
    if (pid_ == 0) {
        error_ = L"Invalid process ID";
        return;
    }

    DWORD access = PROCESS_QUERY_INFORMATION | PROCESS_VM_READ;
#ifndef DEADLOCKED_READ_ONLY
    if (!read_only) access |= PROCESS_VM_WRITE | PROCESS_VM_OPERATION;
#else
    (void)read_only;
#endif

    handle_ = OpenProcess(access, FALSE, pid_);
    if (handle_ == nullptr) {
        error_ = L"OpenProcess failed with Windows error " + std::to_wstring(GetLastError());
    }
}

Process::~Process() { close(); }

Process::Process(Process&& other) noexcept
    : pid_(std::exchange(other.pid_, 0)),
      handle_(std::exchange(other.handle_, nullptr)),
      error_(std::move(other.error_)) {}

Process& Process::operator=(Process&& other) noexcept {
    if (this != &other) {
        close();
        pid_ = std::exchange(other.pid_, 0);
        handle_ = std::exchange(other.handle_, nullptr);
        error_ = std::move(other.error_);
    }
    return *this;
}

void Process::close() noexcept {
    if (handle_ != nullptr) {
        CloseHandle(handle_);
        handle_ = nullptr;
    }
}

std::optional<std::uint32_t> Process::find_process_id(const std::wstring_view executable) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return std::nullopt;

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::optional<std::uint32_t> found;

    if (Process32FirstW(snapshot, &entry) != FALSE) {
        do {
            if (_wcsicmp(entry.szExeFile, std::wstring(executable).c_str()) == 0) {
                found = entry.th32ProcessID;
                break;
            }
        } while (Process32NextW(snapshot, &entry) != FALSE);
    }

    CloseHandle(snapshot);
    return found;
}

std::optional<Process> Process::open(const std::wstring_view executable, const bool read_only) {
    const auto process_id = find_process_id(executable);
    if (!process_id) return std::nullopt;
    return Process(*process_id, read_only);
}

bool Process::valid() const noexcept {
    if (pid_ == 0 || handle_ == nullptr) return false;
    DWORD exit_code = 0;
    return GetExitCodeProcess(handle_, &exit_code) != FALSE && exit_code == STILL_ACTIVE;
}

std::vector<std::byte> Process::read_bytes(
    const std::uintptr_t address,
    const std::size_t length
) const {
    std::vector<std::byte> buffer(length);
    if (handle_ == nullptr || length == 0) return buffer;

    SIZE_T bytes_read = 0;
    const BOOL success = ReadProcessMemory(
        handle_,
        reinterpret_cast<const void*>(address),
        buffer.data(),
        buffer.size(),
        &bytes_read
    );
    if (success == FALSE || bytes_read < buffer.size()) buffer.resize(bytes_read);
    return buffer;
}

std::string Process::read_string(
    const std::uintptr_t address,
    const std::size_t maximum_length
) const {
    const auto bytes = read_bytes(address, maximum_length);
    std::string result;
    result.reserve(bytes.size());
    for (const auto byte : bytes) {
        const auto ch = std::to_integer<unsigned char>(byte);
        if (ch == 0) break;
        result.push_back(static_cast<char>(ch));
    }
    return result;
}

std::optional<std::uintptr_t> Process::module_base(const std::wstring_view module_name) const {
    if (handle_ == nullptr) return std::nullopt;
    HANDLE snapshot = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
        pid_
    );
    if (snapshot == INVALID_HANDLE_VALUE) return std::nullopt;

    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::optional<std::uintptr_t> found;

    if (Module32FirstW(snapshot, &entry) != FALSE) {
        do {
            if (_wcsicmp(entry.szModule, std::wstring(module_name).c_str()) == 0) {
                found = reinterpret_cast<std::uintptr_t>(entry.modBaseAddr);
                break;
            }
        } while (Module32NextW(snapshot, &entry) != FALSE);
    }

    CloseHandle(snapshot);
    return found;
}

std::size_t Process::module_size(const std::uintptr_t base) const {
    if (base == 0 || read<std::uint16_t>(base) != 0x5A4D) return 0;
    const auto nt_offset = read<std::uint32_t>(base + 0x3C);
    const auto nt_headers = base + static_cast<std::uintptr_t>(nt_offset);
    if (read<std::uint32_t>(nt_headers) != 0x00004550) return 0;
    return read<std::uint32_t>(nt_headers + 24 + 56);
}

std::vector<std::byte> Process::dump_module(const std::uintptr_t base) const {
    const auto size = module_size(base);
    if (size == 0) return {};
    return read_bytes(base, size);
}

std::optional<std::uintptr_t> Process::scan(
    const std::string_view pattern,
    const std::uintptr_t base
) const {
    const auto parsed = parse_pattern(pattern);
    if (!parsed) return std::nullopt;
    const auto memory = dump_module(base);
    if (memory.size() < 500 || memory.size() < parsed->first.size()) return std::nullopt;
    const auto offset = scan_normal(parsed->first, parsed->second, memory);
    if (!offset) return std::nullopt;
    return base + *offset;
}

std::uintptr_t Process::relative_address(
    const std::uintptr_t instruction,
    const std::size_t displacement_offset,
    const std::size_t instruction_size
) const {
    const auto displacement = read<std::int32_t>(instruction + displacement_offset);
    const auto next = static_cast<std::intptr_t>(instruction + instruction_size);
    return static_cast<std::uintptr_t>(next + static_cast<std::intptr_t>(displacement));
}

std::optional<std::uintptr_t> Process::module_export(
    const std::uintptr_t base,
    const std::string_view export_name
) const {
    if (base == 0 || read<std::uint16_t>(base) != 0x5A4D) return std::nullopt;
    const auto nt_offset = static_cast<std::uintptr_t>(read<std::uint32_t>(base + 0x3C));
    const auto nt_headers = base + nt_offset;
    if (read<std::uint32_t>(nt_headers) != 0x00004550) return std::nullopt;

    const auto optional_header = nt_headers + 24;
    const auto optional_magic = read<std::uint16_t>(optional_header);
    const std::uintptr_t directory_offset =
        optional_magic == 0x20B ? 112 : (optional_magic == 0x10B ? 96 : 0);
    if (directory_offset == 0) return std::nullopt;

    const auto export_rva = read<std::uint32_t>(optional_header + directory_offset);
    if (export_rva == 0) return std::nullopt;

    const auto directory = base + export_rva;
    const auto name_count = std::min<std::uint32_t>(read<std::uint32_t>(directory + 24), 65536);
    const auto functions_rva = read<std::uint32_t>(directory + 28);
    const auto names_rva = read<std::uint32_t>(directory + 32);
    const auto ordinals_rva = read<std::uint32_t>(directory + 36);

    for (std::uint32_t i = 0; i < name_count; ++i) {
        const auto name_rva = read<std::uint32_t>(base + names_rva + i * 4U);
        if (read_string(base + name_rva) != export_name) continue;

        const auto ordinal = read<std::uint16_t>(base + ordinals_rva + i * 2U);
        const auto function_rva = read<std::uint32_t>(base + functions_rva + ordinal * 4U);
        if (function_rva == 0) return std::nullopt;
        return base + function_rva;
    }
    return std::nullopt;
}

std::optional<std::uintptr_t> Process::interface_offset(
    const std::uintptr_t base,
    const std::string_view interface_name
) const {
    const auto create_interface = module_export(base, "CreateInterface");
    if (!create_interface) return std::nullopt;

    const auto export_address = *create_interface + 0x10;
    const auto registration_slot = relative_address(export_address, 0x03, 0x07);
    auto entry = read<std::uintptr_t>(registration_slot);
    std::unordered_set<std::uintptr_t> visited;

    while (entry != 0 && visited.insert(entry).second && visited.size() <= 4096) {
        const auto factory = read<std::uintptr_t>(entry);
        const auto name_address = read<std::uintptr_t>(entry + 0x08);
        const auto next = read<std::uintptr_t>(entry + 0x10);

        if (factory != 0 && name_address != 0) {
            const auto name = read_string(name_address);
            if (name.starts_with(interface_name)) return relative_address(factory, 0x03, 0x07);
        }
        entry = next;
    }
    return std::nullopt;
}

std::optional<std::uintptr_t> Process::find_convar(
    const std::uintptr_t convar_interface,
    const std::string_view convar_name
) const {
    if (convar_interface == 0) return std::nullopt;
    const auto slots = read<std::uintptr_t>(convar_interface + 0x50);
    auto index = static_cast<std::size_t>(read<std::uint16_t>(convar_interface + 0x58));

    for (std::size_t i = 0; i < 0x2000 && index != 0xFFFF; ++i) {
        const auto slot = slots + index * 0x10;
        const auto object = read<std::uintptr_t>(slot);
        if (object != 0) {
            const auto name_address = read<std::uintptr_t>(object);
            if (read_string(name_address) == convar_name) return object;
        }
        index = read<std::uint16_t>(slot + 0xA);
    }
    return std::nullopt;
}

std::uintptr_t Process::interface_function(
    const std::uintptr_t interface_address,
    const std::size_t index
) const {
    const auto vtable = read<std::uintptr_t>(interface_address);
    return read<std::uintptr_t>(vtable + index * sizeof(std::uintptr_t));
}

std::optional<WindowBounds> Process::window_bounds() const {
    if (pid_ == 0) return std::nullopt;
    WindowSearch search{pid_, 0, std::nullopt};
    EnumWindows(visit_window, reinterpret_cast<LPARAM>(&search));
    return search.result;
}

} // namespace deadlocked::win32

#endif // _WIN32
