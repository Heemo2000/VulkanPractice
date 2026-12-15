cmake_minimum_required(VERSION 3.26)
project(VulkanPractice LANGUAGES C CXX)
find_package(Vulkan REQUIRED COMPONENTS shaderc_combined)


add_executable(vulkanPractice
               "src/main.cpp"
               "src/Application.h"
               "src/Application.cpp"
               "src/Utils.h"
               "src/Utils.cpp"
               "src/Resources.h"
               "src/Camera.h"
               "src/Camera.cpp"
               "src/NodeWorld.h"
               "src/Light.h"
               "src/vmaUsage.cpp"
               "src/volkUsage.cpp"
               "src/VulkanResources.h"
               "src/Transform.h"
               "src/Transform.cpp"
               "src/ParticleSystemTest.h"
               "src/ParticleSystemTest.cpp"
               "src/particle_system_management/ParticleResources.h"
               "src/particle_system_management/ParticleSystem.h"
               "src/particle_system_management/ParticleSystem.cpp"
               "src/particle_system_management/Particle.h"
               "src/particle_system_management/Particle.cpp"
               "src/ext/tinygltf/tiny_gltf_v3.c"
               "src/ext/stb_image/stb_image.cpp")


set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    target_compile_options(vulkanPractice PRIVATE /std:c++20)
endif()

add_subdirectory(third-parties/glm)
add_subdirectory(third-parties/SDL EXCLUDE_FROM_ALL)
add_subdirectory(third-parties/volk-1.4.350)
add_subdirectory(third-parties/VulkanMemoryAllocator-3.4.0)


target_link_libraries(vulkanPractice PRIVATE
                      Vulkan::Vulkan
                      SDL3::SDL3
                      glm::glm
                      volk::volk
                      Vulkan::shaderc_combined
                      GPUOpen::VulkanMemoryAllocator)


target_include_directories(vulkanPractice PRIVATE "src/ext/")

add_custom_target(copy_assets ALL
                   COMMAND ${CMAKE_COMMAND} -E echo "Copying shaders..."
                   COMMAND ${CMAKE_COMMAND} -E copy_directory
                   "${CMAKE_SOURCE_DIR}/shaders"
                   "$<TARGET_FILE_DIR:vulkanPractice>/shaders"
                   COMMAND ${CMAKE_COMMAND} -E copy_directory
                   "${CMAKE_SOURCE_DIR}/models"
                   "$<TARGET_FILE_DIR:vulkanPractice>/models"
                   )


add_dependencies(vulkanPractice copy_assets)



add_custom_command(TARGET vulkanPractice POST_BUILD
                   
                   COMMAND ${CMAKE_COMMAND} -E echo "Copying SDL3.dll"
                   COMMAND ${CMAKE_COMMAND} -E copy_if_different
                   "$<TARGET_FILE:SDL3::SDL3>"
                   "$<TARGET_FILE_DIR:vulkanPractice>"
                   )

set_target_properties(vulkanPractice PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:vulkanPractice>")

target_compile_definitions(vulkanPractice PRIVATE TINYGLTF3_ENABLE_FS)

# set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT vulkanPractice)