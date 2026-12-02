use std::{
    ffi::c_void,
    mem::size_of,
    ops::RangeInclusive,
};

use bytemuck::Pod;
use windows_sys::Win32::{
    Foundation::{CloseHandle, HANDLE, HWND, INVALID_HANDLE_VALUE, LPARAM, POINT, RECT},
    System::{
        Diagnostics::{
            Debug::{ReadProcessMemory, WriteProcessMemory},
            ToolHelp::{
                CreateToolhelp32Snapshot, MODULEENTRY32W, Module32FirstW, Module32NextW,
                PROCESSENTRY32W, Process32FirstW, Process32NextW, TH32CS_SNAPMODULE,
                TH32CS_SNAPMODULE32, TH32CS_SNAPPROCESS,
            },
        },
        Threading::{
            OpenProcess, GetExitCodeProcess, PROCESS_QUERY_INFORMATION, PROCESS_VM_OPERATION,
            PROCESS_VM_READ, PROCESS_VM_WRITE,
        },
    },
    UI::WindowsAndMessaging::{EnumWindows, GetClientRect, GetWindowThreadProcessId, IsWindowVisible},
    Graphics::Gdi::ClientToScreen,
};

use glam::IVec2;

use crate::constants::cs2;

/// Windows implementation of the process abstraction used by the game layer.
///
/// This uses documented Win32 process and Tool Help APIs. It does not attempt
/// to bypass process protections or anti-cheat mechanisms.
pub struct Process {
    pub pid: i32,
    handle: HANDLE,
    pub data_range: RangeInclusive<usize>,
    mem_error: Option<String>,
}

impl Process {
    pub fn new(pid: i32) -> Self {
        if pid <= 0 {
            return Self {
                pid,
                handle: std::ptr::null_mut(),
                data_range: 0..=0,
                mem_error: None,
            };
        }

        let mut access = PROCESS_QUERY_INFORMATION | PROCESS_VM_READ;
        #[cfg(not(feature = "read-only"))]
        {
            access |= PROCESS_VM_WRITE | PROCESS_VM_OPERATION;
        }
        let handle = unsafe { OpenProcess(access, 0, pid as u32) };

        let mem_error = if handle.is_null() {
            Some(std::io::Error::last_os_error().to_string())
        } else {
            None
        };

        let mut ret = Self {
            pid,
            handle,
            data_range: 0..=0,
            mem_error,
        };

        if !ret.handle.is_null() {
            let mut min_addr = usize::MAX;
            let mut max_addr = 0usize;

            for &module_name in &cs2::LIBS {
                let Some(base) = ret.module_base_address(module_name) else {
                    continue;
                };

                let size = ret.module_size(base);
                if size == 0 {
                    continue;
                }

                min_addr = min_addr.min(base.saturating_sub(1_000_000));
                max_addr = max_addr.max(base.saturating_add(size).saturating_add(1_000_000));
            }

            if max_addr >= min_addr && max_addr != 0 {
                ret.data_range = min_addr..=max_addr;
            }
        }

        ret
    }

    pub fn mem_error(&self) -> Option<&str> {
        self.mem_error.as_deref()
    }

    pub fn is_valid(&self) -> bool {
        if self.pid <= 0 || self.handle.is_null() {
            return false;
        }

        let mut exit_code = 0u32;
        unsafe { GetExitCodeProcess(self.handle, &mut exit_code) != 0 && exit_code == 259 }
    }

    pub fn read<T: Pod + Default>(&self, address: usize) -> T {
        let mut value = T::default();
        let buffer = bytemuck::bytes_of_mut(&mut value);

        if self.handle.is_null() || buffer.is_empty() {
            return value;
        }

        let mut bytes_read = 0usize;
        unsafe {
            ReadProcessMemory(
                self.handle,
                address as *const c_void,
                buffer.as_mut_ptr().cast(),
                buffer.len(),
                &mut bytes_read,
            );
        }

        value
    }

    pub fn read_as<T: Pod + Default, P: TryFrom<T> + Default>(&self, address: usize) -> P {
        P::try_from(self.read::<T>(address)).unwrap_or_default()
    }

    pub fn read_vec(&self, address: usize, length: usize) -> Vec<u8> {
        let mut buffer = vec![0u8; length];
        if self.handle.is_null() || buffer.is_empty() {
            return buffer;
        }

        let mut bytes_read = 0usize;
        let ok = unsafe {
            ReadProcessMemory(
                self.handle,
                address as *const c_void,
                buffer.as_mut_ptr().cast(),
                buffer.len(),
                &mut bytes_read,
            )
        };

        if ok == 0 || bytes_read < buffer.len() {
            buffer.resize(bytes_read.min(buffer.len()), 0);
        }
        buffer
    }

    pub fn read_typed_vec<T: Pod + Default>(
        &self,
        address: usize,
        stride: usize,
        count: usize,
    ) -> Vec<T> {
        let size = size_of::<T>();
        assert!(stride >= size);

        let total = stride.saturating_mul(count);
        let buffer = self.read_vec(address, total);
        let available_count = buffer.len() / stride.max(1);
        let mut result = vec![T::default(); available_count];

        for (index, item) in result.iter_mut().enumerate() {
            let src_offset = index * stride;
            let dst = bytemuck::bytes_of_mut(item);
            if src_offset + size <= buffer.len() {
                dst.copy_from_slice(&buffer[src_offset..src_offset + size]);
            }
        }

        result
    }

    #[cfg(feature = "read-only")]
    pub fn write<T: Pod>(&self, _address: usize, _value: T) {}

    #[cfg(not(feature = "read-only"))]
    pub fn write<T: Pod>(&self, address: usize, value: T) {
        if self.handle.is_null() {
            return;
        }

        let buffer = bytemuck::bytes_of(&value);
        let mut bytes_written = 0usize;
        unsafe {
            WriteProcessMemory(
                self.handle,
                address as *mut c_void,
                buffer.as_ptr().cast(),
                buffer.len(),
                &mut bytes_written,
            );
        }
    }

    pub fn read_string(&self, address: usize) -> String {
        const MAX_LENGTH: usize = 1024;
        let chunk = self.read_vec(address, MAX_LENGTH);
        let length = chunk.iter().position(|&byte| byte == 0).unwrap_or(chunk.len());
        String::from_utf8(chunk[..length].to_vec()).unwrap_or_default()
    }

    pub fn read_bytes(&self, address: usize, count: usize) -> Vec<u8> {
        self.read_vec(address, count)
    }

    pub fn module_base_address(&self, module_name: &str) -> Option<usize> {
        if self.handle.is_null() {
            return None;
        }

        let snapshot = unsafe {
            CreateToolhelp32Snapshot(
                TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
                self.pid as u32,
            )
        };
        if snapshot.is_null() || snapshot == INVALID_HANDLE_VALUE {
            return None;
        }

        let mut entry = MODULEENTRY32W::default();
        entry.dwSize = size_of::<MODULEENTRY32W>() as u32;

        let mut found = None;
        let mut has_entry = unsafe { Module32FirstW(snapshot, &mut entry) } != 0;
        while has_entry {
            let name_length = entry.szModule.iter().position(|&value| value == 0)
                .unwrap_or(entry.szModule.len());
            let name = String::from_utf16_lossy(&entry.szModule[..name_length]);

            if name.eq_ignore_ascii_case(module_name) {
                let address = entry.modBaseAddr as usize;
                utils::debug!("found module {module_name} at {address:X}");
                found = Some(address);
                break;
            }

            has_entry = unsafe { Module32NextW(snapshot, &mut entry) } != 0;
        }

        unsafe { CloseHandle(snapshot) };
        if found.is_none() {
            utils::warn!("module {module_name} not found");
        }
        found
    }

    pub fn dump_module(&self, address: usize) -> Vec<u8> {
        let size = self.module_size(address);
        if size == 0 {
            return Vec::new();
        }
        self.read_bytes(address, size)
    }

    pub fn scan(&self, pattern: &str, base_address: usize) -> Option<usize> {
        let mut bytes = Vec::new();
        let mut mask = Vec::new();

        for token in pattern.split_whitespace() {
            if token == "?" || token == "??" {
                bytes.push(0);
                mask.push(0);
            } else if token.len() == 2 {
                match u8::from_str_radix(token, 16) {
                    Ok(byte) => {
                        bytes.push(byte);
                        mask.push(0xFF);
                    }
                    Err(_) => utils::warn!(
                        "unrecognized pattern token \"{token}\" in pattern {pattern}"
                    ),
                }
            } else {
                utils::warn!("unrecognized pattern token \"{token}\" in pattern {pattern}");
            }
        }

        if bytes.is_empty() || bytes.len() != mask.len() {
            return None;
        }

        let module = self.dump_module(base_address);
        if module.len() < 500 || module.len() < bytes.len() {
            return None;
        }

        #[cfg(target_arch = "x86_64")]
        let match_offset = if bytes.len() <= 32
            && mask[0] == 0xFF
            && is_x86_feature_detected!("avx2")
        {
            scan_simd(&bytes, &mask, &module)
        } else {
            scan_normal(&bytes, &mask, &module)
        };

        #[cfg(not(target_arch = "x86_64"))]
        let match_offset = scan_normal(&bytes, &mask, &module);

        if let Some(offset) = match_offset {
            return Some(base_address + offset);
        }

        utils::info!("pattern {pattern} not found, might be outdated");
        None
    }

    pub fn get_relative_address(
        &self,
        instruction: usize,
        offset: usize,
        instruction_size: usize,
    ) -> usize {
        let displacement = self.read::<i32>(instruction + offset);
        instruction
            .wrapping_add(instruction_size)
            .wrapping_add(displacement as usize)
    }

    pub fn get_interface_offset(&self, base_address: usize, interface_name: &str) -> Option<usize> {
        let create_interface = self.get_module_export(base_address, "CreateInterface")?;
        let mut entry_point = create_interface;
        let mut code = self.read_vec(entry_point, 32);

        // Follow a common relative-jump thunk before locating the global
        // InterfaceReg list head.
        if code.first() == Some(&0xE9) {
            entry_point = self.get_relative_address(entry_point, 1, 5);
            code = self.read_vec(entry_point, 32);
        }
        if code.len() < 16 {
            return None;
        }

        let mut registry_head = 0usize;
        for index in 0..12usize {
            if index + 7 > code.len() {
                break;
            }
            if (code[index] == 0x48 || code[index] == 0x4C)
                && code[index + 1] == 0x8B
                && code[index + 2] & 0xC7 == 0x05
            {
                let slot = self.get_relative_address(entry_point + index, 3, 7);
                registry_head = self.read(slot);
                if registry_head != 0 {
                    break;
                }
            }
        }

        if registry_head == 0 {
            utils::warn!("could not resolve CreateInterface registry in module 0x{base_address:X}");
            return None;
        }

        let mut entry = registry_head;
        let mut visited = std::collections::HashSet::new();
        while entry != 0 && visited.insert(entry) && visited.len() <= 1024 {
            let factory: usize = self.read(entry);
            let name_address: usize = self.read(entry + 0x08);
            let next: usize = self.read(entry + 0x10);

            if factory != 0 && name_address != 0 {
                let name = self.read_string(name_address);
                if name.starts_with(interface_name) {
                    if let Some(instance) = self.get_factory_instance(factory) {
                        return Some(instance);
                    }
                    utils::warn!("found interface registration {name}, but could not resolve its factory instance");
                    return None;
                }
            }
            entry = next;
        }

        utils::warn!("interface {interface_name} not found");
        None
    }

    fn get_factory_instance(&self, mut factory: usize) -> Option<usize> {
        let mut code = self.read_vec(factory, 32);
        if code.len() < 16 {
            return None;
        }

        // Follow a direct E9 jump thunk if present.
        if code.first() == Some(&0xE9) {
            factory = self.get_relative_address(factory, 1, 5);
            code = self.read_vec(factory, 32);
        }

        let start = if code.starts_with(&[0xF3, 0x0F, 0x1E, 0xFA]) {
            4
        } else {
            0
        };

        for index in start..(start + 12).min(code.len().saturating_sub(8)) {
            if code[index] != 0x48
                || (code[index + 1] != 0x8B && code[index + 1] != 0x8D)
                || code[index + 2] != 0x05
            {
                continue;
            }
            if code[index + 7] != 0xC3
                && (index + 8 >= code.len() || code[index + 8] != 0xC3)
            {
                continue;
            }

            let target = self.get_relative_address(factory + index, 3, 7);
            if code[index + 1] == 0x8D {
                return Some(target);
            }
            let instance: usize = self.read(target);
            return (instance != 0).then_some(instance);
        }

        None
    }

    pub fn window_bounds(&self) -> Option<(IVec2, IVec2)> {
        if self.pid <= 0 {
            return None;
        }

        struct Search {
            pid: u32,
            best_area: i64,
            bounds: Option<(IVec2, IVec2)>,
        }

        unsafe extern "system" fn visit_window(hwnd: HWND, lparam: LPARAM) -> i32 {
            let search = unsafe { &mut *(lparam as *mut Search) };
            let mut pid = 0u32;
            if unsafe { GetWindowThreadProcessId(hwnd, &mut pid) } == 0
                || pid != search.pid
                || unsafe { IsWindowVisible(hwnd) } == 0
            {
                return 1;
            }

            let mut rect = RECT::default();
            if unsafe { GetClientRect(hwnd, &mut rect) } == 0 {
                return 1;
            }

            let width = rect.right - rect.left;
            let height = rect.bottom - rect.top;
            if width <= 0 || height <= 0 {
                return 1;
            }

            let mut origin = POINT { x: rect.left, y: rect.top };
            if unsafe { ClientToScreen(hwnd, &mut origin) } == 0 {
                return 1;
            }

            let area = i64::from(width) * i64::from(height);
            if area > search.best_area {
                search.best_area = area;
                search.bounds = Some((
                    IVec2::new(origin.x, origin.y),
                    IVec2::new(width, height),
                ));
            }

            1
        }

        let mut search = Search {
            pid: self.pid as u32,
            best_area: 0,
            bounds: None,
        };
        unsafe {
            EnumWindows(
                Some(visit_window),
                &mut search as *mut Search as LPARAM,
            );
        }
        search.bounds
    }

    /// Resolve an exported symbol from a loaded PE image.
    pub fn get_module_export(&self, base_address: usize, export_name: &str) -> Option<usize> {
        if self.read::<u16>(base_address) != 0x5A4D {
            return None;
        }

        let nt_offset = self.read::<u32>(base_address + 0x3C) as usize;
        let nt_headers = base_address.checked_add(nt_offset)?;
        if self.read::<u32>(nt_headers) != 0x0000_4550 {
            return None;
        }

        let optional_header = nt_headers.checked_add(24)?;
        let optional_magic = self.read::<u16>(optional_header);
        let data_directory_offset = match optional_magic {
            0x20B => 112, // PE32+
            0x10B => 96,  // PE32
            _ => return None,
        };

        let export_rva = self.read::<u32>(optional_header + data_directory_offset) as usize;
        if export_rva == 0 {
            return None;
        }

        let export_directory = base_address.checked_add(export_rva)?;
        let number_of_names = self.read::<u32>(export_directory + 24).min(65_536);
        let functions_rva = self.read::<u32>(export_directory + 28) as usize;
        let names_rva = self.read::<u32>(export_directory + 32) as usize;
        let ordinals_rva = self.read::<u32>(export_directory + 36) as usize;

        for index in 0..number_of_names as usize {
            let name_rva = self.read::<u32>(base_address + names_rva + index * 4) as usize;
            if self.read_string(base_address + name_rva) != export_name {
                continue;
            }

            let ordinal = self.read::<u16>(base_address + ordinals_rva + index * 2) as usize;
            let function_rva =
                self.read::<u32>(base_address + functions_rva + ordinal * 4) as usize;
            if function_rva == 0 {
                return None;
            }

            return base_address.checked_add(function_rva);
        }

        utils::warn!("export {export_name} could not be found");
        None
    }

    pub fn get_convar(&self, convar_interface: usize, convar_name: &str) -> Option<usize> {
        if convar_interface == 0 {
            return None;
        }

        let slots = self.read::<usize>(convar_interface + 0x50);
        let mut index = self.read::<u16>(convar_interface + 0x58) as usize;

        for _ in 0..0x2000 {
            if index == 0xffff {
                break;
            }

            let slot = slots + index * 0x10;
            let object = self.read::<usize>(slot);
            if object != 0 {
                let name_address: usize = self.read(object);
                if self.read_string(name_address) == convar_name {
                    return Some(object);
                }
            }

            index = self.read::<u16>(slot + 0xA) as usize;
        }

        utils::warn!("did not find convar {convar_name}");
        None
    }

    /// Return the PE image size from IMAGE_OPTIONAL_HEADER.SizeOfImage.
    pub fn module_size(&self, address: usize) -> usize {
        if address == 0 || self.read::<u16>(address) != 0x5A4D {
            return 0;
        }

        let nt_offset = self.read::<u32>(address + 0x3C) as usize;
        let nt_headers = address.saturating_add(nt_offset);
        if self.read::<u32>(nt_headers) != 0x0000_4550 {
            return 0;
        }

        let optional_header = nt_headers.saturating_add(24);
        self.read::<u32>(optional_header + 56) as usize
    }

    pub fn get_interface_function(&self, interface_address: usize, index: usize) -> usize {
        self.read(self.read::<usize>(interface_address) + (index * 8))
    }

    fn get_pid(process_name: &str) -> Option<i32> {
        let snapshot = unsafe { CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0) };
        if snapshot.is_null() || snapshot == INVALID_HANDLE_VALUE {
            return None;
        }

        let mut entry = PROCESSENTRY32W::default();
        entry.dwSize = size_of::<PROCESSENTRY32W>() as u32;

        let mut found = None;
        let mut has_entry = unsafe { Process32FirstW(snapshot, &mut entry) } != 0;
        while has_entry {
            let name_length = entry.szExeFile.iter().position(|&value| value == 0)
                .unwrap_or(entry.szExeFile.len());
            let executable = String::from_utf16_lossy(&entry.szExeFile[..name_length]);

            if executable.eq_ignore_ascii_case(process_name) {
                found = Some(entry.th32ProcessID as i32);
                break;
            }

            has_entry = unsafe { Process32NextW(snapshot, &mut entry) } != 0;
        }

        unsafe { CloseHandle(snapshot) };
        found
    }

    pub fn open(process_name: &str) -> Option<Process> {
        let pid = Self::get_pid(process_name)?;
        // Keep the Process object even when OpenProcess is denied. The caller
        // can then surface mem_error instead of silently treating CS2 as absent.
        Some(Process::new(pid))
    }
}

impl Drop for Process {
    fn drop(&mut self) {
        if !self.handle.is_null() {
            unsafe { CloseHandle(self.handle) };
            self.handle = std::ptr::null_mut();
        }
    }
}

fn scan_normal(bytes: &[u8], mask: &[u8], module: &[u8]) -> Option<usize> {
    if bytes.is_empty() || bytes.len() != mask.len() || module.len() < bytes.len() {
        return None;
    }

    let last_start = module.len() - bytes.len();
    'outer: for start in 0..=last_start {
        for index in 0..bytes.len() {
            if mask[index] == 0xFF && module[start + index] != bytes[index] {
                continue 'outer;
            }
        }
        return Some(start);
    }

    None
}


#[cfg(target_arch = "x86_64")]
fn scan_simd(bytes: &[u8], mask: &[u8], module: &[u8]) -> Option<usize> {
    use std::arch::x86_64::{
        __m256i, _mm256_and_si256, _mm256_loadu_si256, _mm256_testz_si256, _mm256_xor_si256,
    };

    let pattern_length = bytes.len();
    if pattern_length == 0 || pattern_length > 32 || module.len() < 32 {
        return None;
    }
    assert_eq!(mask.len(), pattern_length);
    if mask[0] != 0xFF {
        return scan_normal(bytes, mask, module);
    }

    let stop_index = module.len() - 32;

    let mut pattern_padded = [0u8; 32];
    let mut mask_padded = [0u8; 32];
    pattern_padded[..pattern_length].copy_from_slice(bytes);
    mask_padded[..pattern_length].copy_from_slice(mask);

    let pattern = unsafe { _mm256_loadu_si256(pattern_padded.as_ptr().cast::<__m256i>()) };
    let mask = unsafe { _mm256_loadu_si256(mask_padded.as_ptr().cast::<__m256i>()) };

    for index in 0..=stop_index {
        if module[index] != bytes[0] {
            continue;
        }
        let module_bytes =
            unsafe { _mm256_loadu_si256(module.as_ptr().add(index).cast::<__m256i>()) };
        let pattern_xor = unsafe { _mm256_xor_si256(module_bytes, pattern) };
        let masked = unsafe { _mm256_and_si256(pattern_xor, mask) };

        if unsafe { _mm256_testz_si256(masked, masked) } == 1 {
            return Some(index);
        }
    }

    None
}
