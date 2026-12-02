use std::collections::{HashMap, HashSet};

use crate::os::process::Process;

pub struct Schema {
    scopes: HashMap<String, ModuleScope>,
}

impl Schema {
    pub fn new(process: &Process, schema_module: usize) -> Option<Self> {
        #[cfg(target_os = "linux")]
        let (schema_system, type_scopes_len, type_scopes_vec) = {
            let signature = process.scan(
                "48 8b 05 ? ? ? ? 48 8d 15 ? ? ? ? 4c 89 e9",
                schema_module,
            )?;
            let pointer = process.get_relative_address(signature, 3, 7);
            let schema_system: usize = process.read(pointer);
            let count: i32 = process.read(schema_system + 0x1F0);
            let scopes: usize = process.read(schema_system + 0x1F8);
            (schema_system, count, scopes)
        };

        #[cfg(windows)]
        let (schema_system, type_scopes_len, type_scopes_vec) = {
            // Windows CS2 uses a different SchemaSystem signature and layout.
            // The signature resolves directly to the SchemaSystem object.
            let signature = process.scan(
                "4C 8D 35 ? ? ? ? 0F 28 45",
                schema_module,
            )?;
            let schema_system = process.get_relative_address(signature, 3, 7);
            let registration_count: i32 = process.read(schema_system + 0x280);
            let count: i32 = process.read(schema_system + 0x190);
            let scopes: usize = process.read(schema_system + 0x198);

            if !(1..=1_000_000).contains(&registration_count)
                || !(1..=512).contains(&count)
                || scopes == 0
            {
                utils::warn!(
                    "Windows SchemaSystem validation failed (registrations={registration_count}, scopes={count}, vector=0x{scopes:X})"
                );
                return None;
            }

            (schema_system, count, scopes)
        };

        #[cfg(not(any(target_os = "linux", windows)))]
        compile_error!("only Linux and Windows are supported.");

        let _ = schema_system;
        if !(1..=512).contains(&type_scopes_len) || type_scopes_vec == 0 {
            utils::warn!(
                "invalid SchemaSystem type-scope vector (count={type_scopes_len}, address=0x{type_scopes_vec:X})"
            );
            return None;
        }

        let mut scopes = HashMap::new();
        for i in 0..type_scopes_len as usize {
            let type_scope_address: usize = process.read(type_scopes_vec + (i * 8));
            if type_scope_address == 0 {
                continue;
            }
            let type_scope = ModuleScope::new(process, type_scope_address);
            if !type_scope.name.is_empty() {
                scopes.insert(type_scope.name.clone(), type_scope);
            }
        }

        Some(Self { scopes })
    }

    #[allow(unused)]
    pub fn get(&self, library: &str, class: &str, field: &str) -> Option<usize> {
        let scope = self.scopes.get(library)?;
        let class = scope.get_class(class)?;
        class.get(field)
    }

    pub fn get_library(&self, library: &str) -> Option<&ModuleScope> {
        self.scopes.get(library)
    }
}

pub struct ModuleScope {
    name: String,
    classes: HashMap<String, Class>,
}

impl ModuleScope {
    fn new(process: &Process, address: usize) -> Self {
        let name = process.read_string(address + 0x08);
        let mut classes = HashMap::new();

        #[cfg(target_os = "linux")]
        {
            // Linux TypeScope hash table layout.
            for bucket in 0..256 {
                let mut current_element: usize =
                    process.read(address + 0x600 + (bucket * 0x48));

                while current_element != 0 {
                    let data: usize = process.read(current_element + 0x10);
                    insert_class(process, &mut classes, data);
                    current_element = process.read(current_element + 0x08);
                }
            }

            // The Linux free-list layout differs from the Windows layout.
            let mut current_blob: usize = process.read(address + 0x580);
            let mut visited = HashSet::new();
            while current_blob != 0
                && visited.insert(current_blob)
                && visited.len() <= 0x10000
            {
                let data: usize = process.read(current_blob + 0x10);
                if process.data_range.contains(&data) {
                    insert_class(process, &mut classes, data);
                }
                current_blob = process.read(current_blob);
            }
        }

        #[cfg(windows)]
        {
            // Windows TypeScope::class_hash is at +0x560. Its hash table
            // contains 256 buckets, each 0x18 bytes, and two node chains.
            let class_hash = address + 0x560;
            let mut visited_nodes = HashSet::new();

            for bucket in 0..256usize {
                let bucket_address = class_hash + 0x60 + bucket * 0x18;
                for head_offset in [0x08usize, 0x10usize] {
                    let mut node: usize = process.read(bucket_address + head_offset);
                    let mut steps = 0usize;

                    while node != 0
                        && visited_nodes.insert(node)
                        && steps < 0x10000
                    {
                        steps += 1;
                        let data: usize = process.read(node + 0x10);
                        insert_class(process, &mut classes, data);
                        node = process.read(node + 0x08);
                    }
                }
            }

            // Also walk the TypeScope hash table's free list. This captures
            // class entries that are not reachable from the committed buckets.
            let mut free_node: usize = process.read(class_hash + 0x20);
            let peak_allocated: i32 = process.read(class_hash + 0x10);
            let mut visited_free = HashSet::new();
            let free_limit = peak_allocated.clamp(0, 0x10000) as usize;

            for _ in 0..free_limit {
                if free_node == 0 || !visited_free.insert(free_node) {
                    break;
                }

                let data: usize = process.read(free_node + 0x10);
                if process.data_range.contains(&data) {
                    insert_class(process, &mut classes, data);
                }
                free_node = process.read(free_node);
            }
        }

        Self { name, classes }
    }

    pub fn get(&self, class: &str, field: &str) -> Option<usize> {
        let Some(c) = self.classes.get(class) else {
            utils::warn!("could not find class {class}");
            return None;
        };
        let f = c.get(field);
        if f.is_none() {
            utils::warn!("could not find field {field} in class {class}");
        }
        f
    }

    pub fn get_class(&self, class: &str) -> Option<&Class> {
        self.classes.get(class)
    }
}

fn insert_class(process: &Process, classes: &mut HashMap<String, Class>, data: usize) {
    if data == 0 {
        return;
    }

    let class = Class::new(process, data);
    if !class.name.is_empty() {
        classes.insert(class.name.clone(), class);
    }
}

pub struct Class {
    name: String,
    fields: HashMap<String, usize>,
    size: i32,
}

impl Class {
    fn new(process: &Process, address: usize) -> Self {
        let name = process.read_string(process.read(address + 0x08));

        let mut fields = HashMap::new();
        let field_count: i16 = process.read(address + 0x24);
        let size = process.read(address + 0x20);
        if !(0..=20000).contains(&field_count) {
            return Self { name, fields, size };
        }
        let fields_vec: usize = process.read(address + 0x30);
        for i in 0..field_count as usize {
            let field = Field::new(process, fields_vec + (0x20 * i));
            if !field.name.is_empty() {
                fields.insert(field.name, field.offset);
            }
        }
        Self { name, fields, size }
    }

    fn get(&self, field: &str) -> Option<usize> {
        self.fields.get(field).copied()
    }

    pub fn size(&self) -> i32 {
        self.size
    }
}

struct Field {
    name: String,
    offset: usize,
}

impl Field {
    fn new(process: &Process, address: usize) -> Self {
        let name = process.read_string(process.read(address));
        let offset = process.read::<i32>(address + 0x10) as usize;

        Self { name, offset }
    }
}
