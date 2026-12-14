# Olivia

my game engine pet project, I will explore the architecture as I go.

## current stack

- cmake - build system
- c++ 20
- sdl3 - platform layer
- vulkan - graphics api (using volk)
- VMA - GPU memory allocation
- Slang - shaders compiled to SPIR-V at build time. CMake looks for `slangc` in the Vulkan SDK or on `PATH`.