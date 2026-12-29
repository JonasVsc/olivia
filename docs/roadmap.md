# Olivia C23 roadmap

Olivia lets agents write game logic in C23, artists create assets in
Blender, and developers edit and play a game without restarting the editor
after each code change. Keep compilation, loading and frame times low as
each capability lands.

Tasks 004 through 019 are complete.
See the [specification](specification.md)
for current behavior and the [task log](tasks/README.md) for verified results.

## Delivery sequence

| Task | Outcome | Demonstration |
| --- | --- | --- |
| [004](tasks/004.md) | Independent game projects, desktop editor and C23 hot reload | Position the triangle, enter Play, change its speed in C and continue from the same position. |
| [005](tasks/005.md) | 3D camera, depth testing and the first Blender mesh | [Orbit a static mesh exported from Blender](README.md#orbit-a-blender-mesh) and check scale, orientation and occlusion. |
| [006](tasks/006.md) | Incremental asset compiler and optimized binary formats | [Change one of two meshes](../examples/mesh_viewer/README.md#compare-two-standalone-builds), rebuild only its binary and load it with the same standalone game without Blender. |
| [007](tasks/007.md) | Physically based rendering (PBR), materials, textures and lighting | [Compare a reference scene](README.md#compare-pbr-in-the-game-editor-and-browser) across Vulkan and WebGPU with a fixed camera, light, exposure and color transform. |
| [008](tasks/008.md) | Blender integration and asset hot reload | [Edit a mesh or material in Blender](README.md#reload-a-blender-edit-during-play) and see the update in the running game without resetting the simulation. |
| [009](tasks/009.md) | Persistent scenes, hierarchy and inspector | [Move the marker and change its parent](README.md#edit-and-save-a-scene), save, reopen and compare the editor with the game. |
| [010](tasks/010.md) | Olivia preview in the Blender viewport | [Compare the same scene in Blender, Olivia Editor and the standalone game](README.md#preview-olivia-in-blender), then change the copper finish and refresh. |
| [011](tasks/011.md) | Auto Export on Save in Blender | [Enable the option](README.md#reload-a-blender-edit-during-play), edit the mesh and press **Ctrl+S**. See the change in Olivia Editor without restarting **Play**. |
| [012](tasks/012.md) | Shared C23 GUI for the editor and games | Use the inspector, then [edit the game's HUD](README.md#edit-a-game-screen-in-c23) during **Play**. Verify the same controls on desktop and web. |
| [013](tasks/013.md) | Olivia Launcher | [Choose a projects folder](README.md#manage-games-in-olivia-launcher) with the native picker, create a game, reopen it in the editor and restore it from the system trash. |
| [014](tasks/014.md) | Shared C23 launcher screen | [Run the screen test without a window](README.md#test-the-olivia-ui-launcher-screen-without-a-window) to create `Ação`, navigate 150 projects and scroll build output through Olivia UI. |
| [015](tasks/015.md) | Windows and Linux launchers with Olivia UI | [Create a game by keyboard](README.md#navigate-the-launcher-by-keyboard), scroll to the end of its path and open it in the editor from the shared C23 screen. |
| [016](tasks/016.md) | Project assets in Olivia Editor | [Browse project assets](README.md#browse-project-assets) with **F3** and select a mesh or scene. |
| [017](tasks/017.md) | Blender editing from the Content Browser | [Open a mesh or scene in Blender](README.md#open-an-asset-in-blender), save a scene placement and reopen the editor. |
| [018](tasks/018.md) | Editor docking model | Run [the docking test](tasks/018.md#verification) to move, close, reopen and resize panels without a window. |
| [019](tasks/019.md) | Dockable editor workspace | [Arrange the editor panels](README.md#arrange-the-editor-panels), edit the scene and return from Play to the same layout. |

## Keep projects independent

- **Engine** — Provide a small public C23 interface for reusable systems
  such as timing, input, platform services and graphics. Keep game and
  editor dependencies out of the engine.
- **Game** — Own scripts, tests, scenes, asset sources and agent instructions
  in a project that can live in its own repository. Use the public interface
  to build against Olivia.
- **Editor** — Open a game project, edit the scene and run a temporary play
  session. During desktop development, load the game's C23 code as a
  replaceable module. The host keeps the session data alive across reloads.
- **Runtime** — Link the same game code directly into desktop and WebAssembly
  builds for distribution. Exclude the editor, module loader and development
  file watchers.
- **Tools** — Prepare assets outside the running game. Keep asset processing
  independent of the C23 build so a gameplay edit can reuse prepared assets.

## Preserve the artist's intent

Keep `.blend` files as the art sources. Start with the Blender
[glTF exporter](https://docs.blender.org/manual/en/5.0/addons/import_export/scene_gltf2.html)
and binary glTF (`.glb`) for interchange. Convert the supported Principled
BSDF inputs into material parameters. Bake static procedural effects to
textures where appropriate. Translate supported dynamic effects to Slang
and report incompatible nodes with the affected material name.

Use the same Olivia renderer and prepared assets for the editor, game and
[Blender preview](specification.md#blender-viewport-preview).
Compare reference images with matching camera, environment, lights, exposure
and color management. Record tolerances and visible differences. The visual
target is the Olivia preview for supported content. Arbitrary Cycles and
EEVEE graphs can require different rendering techniques.

## Choose formats by measurement

Prepare data once per changed input and target. The game should be able to
upload the resulting buffers and textures without interpreting Blender node
graphs or rebuilding mesh topology.

| Asset | Initial candidates to measure |
| --- | --- |
| Meshes | Indexed buffers ordered for vertex reuse, 16- or 32-bit indices, compact normals and UVs, and quantized positions where precision allows. |
| Textures | Mipmaps and GPU-native blocks, such as BC7 for color and BC5 for normals on compatible devices. Evaluate KTX2 packaging and provide variants for other adapters. |
| Materials and shaders | Parameter blocks referencing shared Slang variants, with SPIR-V for Vulkan and WGSL for WebGPU generated during the build. |
| Animation and scenes | Compact tracks organized for sampling and versioned binary blocks with stable resource identifiers. |

Compare candidates on the same scene and hardware. Check visual quality,
incremental preparation time, time to the first usable frame, CPU and GPU
frame costs, and peak memory. Include transfer and decompression in load
times. Follow the [measurement guide](../context/benchmark/measurement.md)
and publish [benchmark reports](benchmarks/README.md) before drawing
performance conclusions.
