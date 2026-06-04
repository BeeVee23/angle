//
// Copyright 2021 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// libvulkan_loader.cpp:
//    Helper functions for the loading Vulkan libraries.
//

#include "common/vulkan/libvulkan_loader.h"

#include "common/system_utils.h"

namespace angle
{
namespace vk
{
void *OpenLibVulkan()
{
    constexpr const char *kLibVulkanNames[] = {
#if defined(ANGLE_PLATFORM_WINDOWS)
        "vulkan-1.dll",
#elif defined(ANGLE_PLATFORM_APPLE)
        "libvulkan.dylib",
        "libvulkan.1.dylib",
        "libMoltenVK.dylib"
#else
        "libvulkan.so",
        "libvulkan.so.1",
#endif
    };

    constexpr SearchType kSearchTypes[] = {
// On Android and Fuchsia we use the system libvulkan.
#if defined(ANGLE_USE_CUSTOM_LIBVULKAN)
        SearchType::ModuleDir,
#else
        SearchType::SystemDir,
#endif  // defined(ANGLE_USE_CUSTOM_LIBVULKAN)
    };

    for (angle::SearchType searchType : kSearchTypes)
    {
        for (const char *libraryName : kLibVulkanNames)
        {
            void *library = OpenSystemLibraryWithExtension(libraryName, searchType);
            if (library)
            {
                return library;
            }
#if defined(ANGLE_PLATFORM_MACOS)
            if (searchType == SearchType::ModuleDir)
            {
                // When ANGLE is linked dynamically, GetModuleDirectory() points to
                // the "Libraries/" directory within the app bundle where the ANGLE
                // dylibs reside, which is also where libvulkan.dylib is located.
                //
                // When ANGLE is linked statically, GetModuleDirectory() points to the
                // parent directory containing the host module (e.g., Chromium Framework
                // at ".../Versions/A/"), but libvulkan.dylib is still placed in the
                // "Libraries/" subdirectory.
                //
                // Attempt to load from the "Libraries/" subdirectory to support static
                // builds.
                std::string librariesName = std::string("Libraries/") + libraryName;
                library = OpenSystemLibraryWithExtension(librariesName.c_str(), searchType);
                if (library)
                {
                    return library;
                }
            }
#endif
        }
    }

    return nullptr;
}
}  // namespace vk
}  // namespace angle
