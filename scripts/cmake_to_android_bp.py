#!/usr/bin/env python3
import os
import re
import argparse
import sys

# Advanced regex-based CMake parser to handle subdirectories and variable expansion


class CMakeParser:

    def __init__(self, root_cmake_file, initial_variables=None):
        self.root_cmake_file = os.path.abspath(root_cmake_file)
        self.root_dir = os.path.dirname(self.root_cmake_file)
        self.variables = initial_variables or {}
        if 'CMAKE_SOURCE_DIR' not in self.variables:
            self.variables['CMAKE_SOURCE_DIR'] = self.root_dir
        if 'PROJECT_SOURCE_DIR' not in self.variables:
            self.variables['PROJECT_SOURCE_DIR'] = self.root_dir
        self.targets = {}
        self.processed_files = set()

    def parse_file(self, cmake_file):
        cmake_file = os.path.abspath(cmake_file)
        if cmake_file in self.processed_files:
            return
        self.processed_files.add(cmake_file)

        current_dir = os.path.dirname(cmake_file)
        if not os.path.exists(cmake_file):
            print(f"Warning: {cmake_file} not found")
            return

        # Save old values to restore after parsing this file
        old_vars = {
            'CMAKE_CURRENT_SOURCE_DIR': self.variables.get('CMAKE_CURRENT_SOURCE_DIR'),
            'CMAKE_CURRENT_LIST_DIR': self.variables.get('CMAKE_CURRENT_LIST_DIR'),
        }
        self.variables['CMAKE_CURRENT_SOURCE_DIR'] = current_dir
        self.variables['CMAKE_CURRENT_LIST_DIR'] = current_dir

        with open(cmake_file, 'r') as f:
            content = f.read()

        # Remove comments
        content = re.sub(r'#.*', '', content)

        # 1. Parse set() commands
        set_pattern = re.compile(r'set\s*\(\s*(\w+)\s*(.*?)\s*\)', re.DOTALL | re.IGNORECASE)
        for match in set_pattern.finditer(content):
            var_name, var_value = match.groups()
            self.variables[var_name] = self._split_args(var_value, current_dir)

        # 2. Parse add_library/add_executable
        lib_pattern = re.compile(
            r'(add_library|add_executable)\s*\(\s*(\w+)\s*(STATIC|SHARED|MODULE|INTERFACE)?\s*(EXCLUDE_FROM_ALL)?\s*(.*?)\s*\)',
            re.DOTALL | re.IGNORECASE)
        for match in lib_pattern.finditer(content):
            cmd, name, type, exclude, sources_str = match.groups()
            if type and type.upper() == 'ALIAS':
                continue

            sources = self._split_args(sources_str, current_dir)
            if not type:
                type = 'STATIC'

            if name not in self.targets:
                self.targets[name] = {
                    'name': name,
                    'type': type.upper(),
                    'sources': [],
                    'includes': [],
                    'defines': [],
                    'deps': [],
                }
            self.targets[name]['sources'].extend(sources)

        # 3. target_sources, target_include_directories, etc.
        self._parse_target_commands(content, current_dir)

        # 4. Handle add_subdirectory
        sub_pattern = re.compile(r'add_subdirectory\s*\(\s*(.*?)\s*\)', re.DOTALL | re.IGNORECASE)
        for match in sub_pattern.finditer(content):
            sub_dir_raw = match.group(1).split()[0]
            sub_dir = self._expand_variables(sub_dir_raw, current_dir)
            sub_path = os.path.join(current_dir, sub_dir, 'CMakeLists.txt')
            self.parse_file(sub_path)

        # Restore variables
        for k, v in old_vars.items():
            if v is not None:
                self.variables[k] = v
            else:
                self.variables.pop(k, None)

    def _parse_target_commands(self, content, current_dir):
        # target_sources
        ts_pattern = re.compile(
            r'target_sources\s*\(\s*(\w+)\s*(PRIVATE|PUBLIC|INTERFACE)?\s*(.*?)\s*\)',
            re.DOTALL | re.IGNORECASE)
        for match in ts_pattern.finditer(content):
            target, scope, sources_str = match.groups()
            if target in self.targets:
                self.targets[target]['sources'].extend(self._split_args(sources_str, current_dir))

        # target_include_directories
        tid_pattern = re.compile(
            r'target_include_directories\s*\(\s*(\w+)\s*(PRIVATE|PUBLIC|INTERFACE)?\s*(.*?)\s*\)',
            re.DOTALL | re.IGNORECASE)
        for match in tid_pattern.finditer(content):
            target, scope, dirs_str = match.groups()
            if target in self.targets:
                self.targets[target]['includes'].extend(self._split_args(dirs_str, current_dir))

        # target_compile_definitions
        tcd_pattern = re.compile(
            r'target_compile_definitions\s*\(\s*(\w+)\s*(PRIVATE|PUBLIC|INTERFACE)?\s*(.*?)\s*\)',
            re.DOTALL | re.IGNORECASE)
        for match in tcd_pattern.finditer(content):
            target, scope, defs_str = match.groups()
            if target in self.targets:
                self.targets[target]['defines'].extend(self._split_args(defs_str, current_dir))

        # target_link_libraries
        tll_pattern = re.compile(
            r'target_link_libraries\s*\(\s*(\w+)\s*(PRIVATE|PUBLIC|INTERFACE)?\s*(.*?)\s*\)',
            re.DOTALL | re.IGNORECASE)
        for match in tll_pattern.finditer(content):
            target, scope, libs_str = match.groups()
            if target in self.targets:
                self.targets[target]['deps'].extend(self._split_args(libs_str, current_dir))

    def _expand_variables(self, s, current_dir):

        def replace_var(match):
            var_name = match.group(1)
            if var_name in self.variables:
                val = self.variables[var_name]
                return " ".join(val) if isinstance(val, list) else str(val)
            return ""

        return re.sub(r'\$\{(\w+)\}', replace_var, s)

    def _split_args(self, s, current_dir):
        if not s:
            return []
        s = self._expand_variables(s, current_dir)
        # Remove nested quotes
        s = s.replace('"', '')
        args = []
        for arg in re.split(r'\s+', s):
            arg = arg.strip()
            if not arg or arg.startswith('$'):
                continue

            # Keywords to ignore
            if arg.upper() in ["SYSTEM", "PRIVATE", "PUBLIC", "INTERFACE", "BEFORE"]:
                continue

            if '=' not in arg and ('/' in arg or arg.endswith(
                ('.cpp', '.h', '.c', '.cc')) or os.path.isdir(os.path.join(current_dir, arg))):
                # Make path absolute
                abs_arg = os.path.normpath(os.path.join(current_dir, arg))
                arg = abs_arg
            args.append(arg)
        return args


def convert_to_android_bp(targets, output_file, path_prefix, root_dir):
    with open(output_file, 'w') as f:
        f.write("// GENERATED FILE - DO NOT EDIT.\n")
        f.write("// Generated by scripts/cmake_to_android_bp.py\n\n")

        for name, info in targets.items():
            if not info['sources'] and not info['includes'] and not info['deps']:
                continue

            if info['type'] == 'SHARED' or info['type'] == 'MODULE':
                f.write("cc_library_shared {\n")
            else:
                f.write("cc_library_static {\n")

            bp_name = name.replace("-", "_").lower()
            if not bp_name.startswith("angle_"):
                bp_name = "angle_" + bp_name
            f.write(f'    name: "{bp_name}",\n')

            if info['sources']:
                valid_srcs = []

                # Check if we need to copy ../layers to layers_copied
                needs_layers_copy = any(
                    (os.path.normpath(os.path.join(path_prefix, os.path.relpath(s, root_dir)))
                     if path_prefix else os.path.normpath(os.path.relpath(s, root_dir))
                    ).startswith("../layers")
                    for s in info['sources']
                    if s.endswith(('.cpp', '.c', '.cc')))
                if needs_layers_copy:
                    import shutil
                    src_layers = os.path.join(root_dir, "../layers")
                    dest_layers = os.path.join(root_dir, "layers_copied")
                    if os.path.exists(src_layers):
                        # Only copy if not already copied or update it
                        if not os.path.exists(dest_layers):
                            shutil.copytree(src_layers, dest_layers)

                for s in sorted(list(set(info['sources']))):
                    if not s.endswith(('.cpp', '.c', '.cc')):
                        continue
                    rel_s = os.path.relpath(s, root_dir)
                    final_path = os.path.normpath(os.path.join(
                        path_prefix, rel_s)) if path_prefix else os.path.normpath(rel_s)

                    if final_path == "../layers" or final_path.startswith("../layers/"):
                        final_path = final_path.replace("../layers", "layers_copied", 1)
                    elif final_path.startswith(".."):
                        print(
                            f"Warning: Source file {final_path} is outside the BP directory, skipping for Soong compatibility."
                        )
                        continue

                    # Filter out non-Android OS-dependent sources for glslang
                    if "OSDependent/Windows" in final_path or "OSDependent/Web" in final_path:
                        continue

                    if "android/mock" in final_path:
                        continue

                    valid_srcs.append(final_path)

                if valid_srcs:
                    f.write("    srcs: [\n")
                    for s in valid_srcs:
                        f.write(f'        "{s}",\n')
                    f.write("    ],\n")

            if info['includes']:
                valid_includes = []
                for i in sorted(list(set(info['includes']))):
                    if i in ["PRIVATE", "PUBLIC", "INTERFACE"] or i.startswith("-"):
                        continue
                    # Check if the directory exists
                    abs_include = os.path.normpath(i)
                    if os.path.isdir(abs_include):
                        rel_i = os.path.relpath(abs_include, root_dir)
                        final_i = os.path.normpath(os.path.join(
                            path_prefix, rel_i)) if path_prefix else os.path.normpath(rel_i)

                        if final_i == "../layers" or final_i.startswith("../layers/"):
                            final_i = final_i.replace("../layers", "layers", 1)
                        elif final_i.startswith(".."):
                            print(
                                f"Warning: Include directory {final_i} is outside root_dir, skipping for Soong compatibility."
                            )
                            continue

                        if "android/mock" in final_i:
                            continue
                        if final_i == "layers" or final_i.startswith("layers/"):
                            continue

                        valid_includes.append(final_i)
                    else:
                        print(f"Warning: Include directory {abs_include} not found, skipping.")

                if valid_includes:
                    f.write("    export_include_dirs: [\n")
                    for i in valid_includes:
                        f.write(f'        "{i}",\n')
                    f.write("    ],\n")

            f.write("    include_dirs: [\n")
            f.write('        "external/angle/third_party/vulkan-utility-libraries/src/include",\n')
            f.write('        "external/angle/third_party/vulkan-headers/src/include",\n')
            f.write('        "external/angle/third_party/spirv-tools/src/include",\n')
            f.write('        "external/angle/third_party/spirv-headers/src/include",\n')
            f.write('        "external/angle/third_party/glslang/src",\n')
            f.write(
                '        "external/angle/third_party/vulkan-validation-layers/src/tests/layers_copied",\n'
            )
            f.write(
                '        "external/angle/third_party/vulkan-validation-layers/src/tests/layers_copied/external",\n'
            )
            f.write(
                '        "external/angle/third_party/vulkan-validation-layers/src/tests/layers_copied/gpuav/spirv",\n'
            )
            f.write(
                '        "external/angle/third_party/vulkan-validation-layers/src/tests/layers_copied/vulkan",\n'
            )
            f.write(
                '        "external/angle/third_party/vulkan-validation-layers/src/tests/layers_copied/vulkan/generated",\n'
            )
            f.write("    ],\n")

            if bp_name in [
                    "angle_vklayer_utils", "angle_vk_test_framework",
                    "angle_vk_layer_validation_tests", "angle_vk_layer_validation_stress",
                    "angle_vk_layer_validation_undefined", "angle_vklayer_device_profile_api",
                    "angle_vvl_test_icd"
            ]:
                f.write("    local_include_dirs: [\n")
                f.write('        "framework",\n')
                f.write('        ".",\n')
                f.write("    ],\n")

            valid_defines = []
            if info['defines']:
                valid_defines = [
                    d for d in sorted(list(set(info['defines'])))
                    if d not in ["PRIVATE", "PUBLIC", "INTERFACE", "VVL_USE_SLANG"] and
                    not d.startswith("CONFIG_HEADER_FILE") and d.strip()
                ]

            f.write("    cflags: [\n")
            for d in valid_defines:
                # Escape quotes for Soong
                d = d.replace('"', '\\\"')
                f.write(f'        "-D{d}",\n')
            f.write('        "-DVK_ENABLE_BETA_EXTENSIONS",\n')
            f.write('        "-DVK_USE_PLATFORM_ANDROID_KHR",\n')
            f.write('        "-DCONFIG_HEADER_FILE=\\"config.h\\"",\n')
            f.write('        "-DENABLE_OPT=0",\n')
            f.write("    ],\n")

            if info['deps']:
                static_libs = []
                shared_libs = []
                for d in sorted(list(set(info['deps']))):
                    if d in ["PRIVATE", "PUBLIC", "INTERFACE"] or d.startswith("-"):
                        continue

                    if "gtest" in d.lower() or "gtest" in d:
                        static_libs.append("libgtest_ndk_c++")
                        continue
                    if "glslang" in d or "SPIRV" in d:
                        if bp_name != "angle_glslang" and "angle_glslang" not in static_libs:
                            static_libs.append("angle_glslang")
                        continue
                    if d == "vulkan_profiles":
                        static_libs.append("angle_vulkanprofiles")
                        continue
                    if d == "vvl":
                        shared_libs.append("angle_vvl")
                        continue

                    if "::" in d:
                        continue

                    dep_name = d.replace("-", "_").lower()
                    if not dep_name.startswith("angle_"):
                        dep_name = "angle_" + dep_name

                    if dep_name == bp_name:
                        continue

                    if dep_name == "angle_android_glue":
                        if "android_native_app_glue" not in static_libs:
                            static_libs.append("android_native_app_glue")
                        if "libandroid" not in shared_libs:
                            shared_libs.append("libandroid")
                        if "liblog" not in shared_libs:
                            shared_libs.append("liblog")
                        continue

                    if d == "log":
                        shared_libs.append("liblog")
                        continue
                    if d == "android":
                        shared_libs.append("libandroid")
                        continue
                    if "gtest" in d.lower() or "gtest" in dep_name:
                        static_libs.append("libgtest")
                        continue
                    if "glslang" in d.lower():
                        static_libs.append("angle_glslang")
                        continue
                    if "vulkan_profiles" in d.lower():
                        static_libs.append("angle_vulkanprofiles")
                        continue
                    if d == "vvl":
                        static_libs.append("angle_vvl")
                        continue
                    if d == "Vulkan::SafeStruct":
                        static_libs.append("angle_vulkansafestruct")
                        continue
                    if d == "Vulkan::LayerSettings":
                        static_libs.append("angle_vulkanlayersettings")
                        continue
                    if "SPIRV-Tools-opt" in d:
                        static_libs.append("third_party_spirv_tools_src_spvtools_opt")
                        static_libs.append("third_party_spirv_tools_src_spvtools")
                        static_libs.append("third_party_spirv_tools_src_spvtools_val")
                        continue
                    if "SPIRV-Tools" in d and "opt" not in d:
                        static_libs.append("third_party_spirv_tools_src_spvtools")
                        static_libs.append("third_party_spirv_tools_src_spvtools_val")
                        continue

                    if d in targets:
                        if targets[d]['type'] == 'SHARED' or targets[d]['type'] == 'MODULE':
                            shared_libs.append(dep_name)
                            print(f"Debug: Added {dep_name} to shared_libs of {name}")
                        else:
                            static_libs.append(dep_name)
                            print(f"Debug: Added {dep_name} to static_libs of {name}")
                    else:
                        print(f"Debug: Dependency {d} not found in targets for {name}")

                if bp_name == "angle_vk_layer_validation_tests":
                    if "libgtest" not in static_libs:
                        static_libs.append("libgtest")
                    if "angle_glslang" not in static_libs:
                        static_libs.append("angle_glslang")
                    if "angle_vulkanprofiles" not in static_libs:
                        static_libs.append("angle_vulkanprofiles")
                    if "angle_vklayer_utils" not in static_libs:
                        static_libs.append("angle_vklayer_utils")
                    if "angle_vulkansafestruct" not in static_libs:
                        static_libs.append("angle_vulkansafestruct")
                    if "third_party_spirv_tools_src_spvtools_opt" not in static_libs:
                        static_libs.append("third_party_spirv_tools_src_spvtools_opt")
                    if "third_party_spirv_tools_src_spvtools" not in static_libs:
                        static_libs.append("third_party_spirv_tools_src_spvtools")
                    if "third_party_spirv_tools_src_spvtools_val" not in static_libs:
                        static_libs.append("third_party_spirv_tools_src_spvtools_val")
                    if "libnativewindow" not in shared_libs:
                        shared_libs.append("libnativewindow")
                    if "libandroid" not in shared_libs:
                        shared_libs.append("libandroid")

                if bp_name == "angle_vklayer_utils":
                    if "angle_vulkansafestruct" not in static_libs:
                        static_libs.append("angle_vulkansafestruct")
                    if "angle_vulkanlayersettings" not in static_libs:
                        static_libs.append("angle_vulkanlayersettings")

                # Remove duplicates
                static_libs = sorted(list(set(static_libs)))
                shared_libs = sorted(list(set(shared_libs)))

                if static_libs:
                    f.write("    static_libs: [\n")
                    for d in static_libs:
                        f.write(f'        "{d}",\n')
                    f.write("    ],\n")
                if shared_libs:
                    f.write("    shared_libs: [\n")
                    for d in shared_libs:
                        f.write(f'        "{d}",\n')
                    f.write("    ],\n")

                f.write("    header_libs: [\n")
                f.write('        "jni_headers",\n')
                f.write("    ],\n")

            f.write('    sdk_version: \"current\",\n')
            f.write('    stl: \"libc++_static\",\n')
            f.write('    rtti: true,\n')
            f.write("}\n\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--input', required=True, help='Path to root CMakeLists.txt')
    parser.add_argument('--output', required=True, help='Path to output Android.bp')
    parser.add_argument('--prefix', default="", help='Path prefix for sources/includes')
    parser.add_argument('--var', action='append', help='Define initial variable: VAR=VALUE')
    args = parser.parse_args()

    initial_vars = {}
    if args.var:
        for v in args.var:
            if '=' in v:
                name, val = v.split('=', 1)
                initial_vars[name] = val

    cmake_parser = CMakeParser(args.input, initial_vars)
    if "tests/CMakeLists.txt" in args.input:
        cmake_parser.parse_file(os.path.join(cmake_parser.root_dir, "../layers/CMakeLists.txt"))
    cmake_parser.parse_file(args.input)

    convert_to_android_bp(cmake_parser.targets, args.output, args.prefix, cmake_parser.root_dir)


if __name__ == "__main__":
    main()
