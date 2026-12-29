# Olivia C23 project

Olivia builds two C23 games for Windows and Linux with Vulkan and for
browsers with WebGPU. Move the triangle in the default
[minimal game](../examples/minimal_game/game.c) or orbit a Blender model
in the [mesh viewer](#orbit-a-blender-mesh). To create your own game
or open an existing one, [start Olivia Launcher](#manage-games-in-olivia-launcher).
The viewer also has a
[textured lighting reference](#compare-pbr-in-the-game-editor-and-browser).
You can [update Olivia Editor with Ctrl+S in Blender](#reload-a-blender-edit-during-play).
[Arrange the editor panels](#arrange-the-editor-panels),
[browse project assets](#browse-project-assets) and
[open them in Blender](#open-an-asset-in-blender).
To move a mesh and keep its position across sessions,
[edit and save a scene](#edit-and-save-a-scene).
The launcher, inspector and optional [camera HUD](#edit-a-game-screen-in-c23)
share the Olivia UI core.
You can also [preview the saved scene in Blender](#preview-olivia-in-blender)
with the game's camera, materials and lighting.
Both games use **WASD** or the
**arrow keys**. On desktop, press **Escape** or close the window to exit.

Use a C23 compiler, CMake with C23 support, and `slangc` on your path.
The [build](../CMakeLists.txt) also looks for Slang in the Vulkan SDK.
It embeds the shaders in the desktop executable or web page.
Run the commands below from the repository root.

## Build and test on Windows

Install the Vulkan SDK and Visual Studio with the C++ desktop tools.
Use a driver with Vulkan 1.3, dynamic rendering and synchronization2.
In a Visual Studio Developer PowerShell with Clang and Ninja on your path,
build the optimized game and run the simulation test.

```powershell
cmake -S . -B build/release -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure --no-tests=error
.\build\release\olivia.exe
```

For a Visual Studio Debug build with MSVC, run these commands in PowerShell.
Use the Visual Studio generator with MSVC. On the tested Portuguese
installation, Ninja missed header changes when parsing MSVC output.

```powershell
cmake -S . -B build/vs
cmake --build build/vs --config Debug
ctest --test-dir build/vs -C Debug --output-on-failure --no-tests=error
.\build\vs\Debug\olivia.exe
```

## Build and test on Linux

Use Clang, Ninja, the Vulkan headers and loader, and the X11 development
package. Run the game in an X11 or XWayland session with the same Vulkan
requirements as Windows.

The Linux build was cross-compiled on Windows. Interactive testing on
a Linux desktop remains open.

```sh
cmake -S . -B build/linux -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux
ctest --test-dir build/linux --output-on-failure --no-tests=error
./build/linux/olivia
```

On either desktop, expect one passing `olivia_game` test. In the game,
check that moving to an edge keeps the whole triangle visible and that
resizing the window preserves its proportions.

## Build and run on the web

Use Clang with the WebAssembly target, `wasm-ld`, Ninja and Node.js. The
[toolchain](../cmake/wasm32.cmake) builds the game directly for wasm32.
The browser handles the canvas, keyboard events and WebGPU calls.
Use the following commands in PowerShell or a POSIX shell.

```sh
cmake -S . -B build/web -G Ninja --toolchain cmake/wasm32.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/web
ctest --test-dir build/web --output-on-failure --no-tests=error
node tools/serve.mjs build/web
```

Expect one passing `olivia_wasm` test. Open [the local game](http://127.0.0.1:8153/)
in a WebGPU-capable browser and check movement with both sets of keys.
Stop the [local server](../tools/serve.mjs) with **Ctrl+C**. To deploy,
serve only `index.html` and `olivia.wasm` from the same HTTPS directory.
Set the Wasm response type to `application/wasm`.

## Orbit a Blender mesh

The [viewer](../examples/mesh_viewer/CMakeLists.txt) uses Node.js to
compile the included Blender export. Use Node.js 22.2 or newer for
the mesh compiler tests. You only need Blender to edit or
re-export the model. From Developer PowerShell with the Windows tools
above, build the asset first, then the game and editor. Close the game
window before launching the editor.

```powershell
cmake -S examples/mesh_viewer -B build/006/editor -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOLIVIA_BUILD_EDITOR=ON
cmake --build build/006/editor --target olivia_assets
cmake --build build/006/editor
ctest --test-dir build/006/editor --output-on-failure --no-tests=error
.\build\006\editor\olivia.exe
.\build\006\editor\olivia_editor.exe build/006/editor
```

Expect `38 vertices, 204 indices` on first preparation and nine passing
tests, `olivia_mesh_compiler`, `olivia_mesh_file`, `olivia_game`,
`olivia_session`, `olivia_dock`, `olivia_workspace`, `olivia_catalog`,
`olivia_browser` and `olivia_blender`.
On Linux, use the same CMake options and launch
`./build/006/editor/olivia` or `./build/006/editor/olivia_editor build/006/editor`.

1. Look for an orange arrow pointing up with a tab on the right. At
   960 × 540 in **Play**, the blue plaque behind it spans about 234 pixels.
2. In the editor, press **F5** to enter **Play**. The standalone game
   and browser start in play. Hold **D** or **Right** for one second
   to see the space between the solids. Continue another second until
   the plaque hides the arrow.
3. Use **A** or **Left** to reverse direction and **W/S** or **Up/Down**
   to change elevation. Resize the window and check the proportions.
   In the editor, press **F5** again to return to the initial view.

For the web version, run these commands with Node.js and the Wasm
tools above. Expect `olivia_mesh_compiler` and `olivia_wasm` to pass. Open the
[local viewer](http://127.0.0.1:8153/), repeat the orbit and stop the
server with **Ctrl+C**.

```powershell
cmake -S examples/mesh_viewer -B build/006/web -G Ninja --toolchain "$PWD/cmake/wasm32.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build build/006/web
ctest --test-dir build/006/web --output-on-failure --no-tests=error
node tools/serve.mjs build/006/web
```

## Compare PBR in the game, editor and browser

Compare physically based rendering (PBR) with a fixed camera and
light. Use Node.js 22.2 or newer and the desktop and web tools above.
In Developer PowerShell at the repository root, build both versions
from the same [Blender export](../examples/mesh_viewer/reference.glb).

```powershell
cmake -S examples/mesh_viewer -B build/007/editor -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOLIVIA_BUILD_EDITOR=ON -DVIEWER_PBR=ON
cmake --build build/007/editor
ctest --test-dir build/007/editor --output-on-failure --no-tests=error
cmake -S examples/mesh_viewer -B build/007/web -G Ninja --toolchain "$PWD/cmake/wasm32.cmake" -DCMAKE_BUILD_TYPE=Release -DVIEWER_PBR=ON
cmake --build build/007/web
ctest --test-dir build/007/web --output-on-failure --no-tests=error
./build/007/editor/olivia.exe
./build/007/editor/olivia_editor.exe build/007/editor
node tools/serve.mjs build/007/web
```

Expect 6,433 vertices, 35,718 indices and the same nine desktop and
two web tests as the marker. Close each window to launch the next
program. Open the [browser viewer](http://127.0.0.1:8153/) and stop the
server with **Ctrl+C** when done.

![WebGPU capture with teal ceramic, polished and rough copper above a two-row color chart](reference.png)

1. Press **F5** in the editor. Compare the initial views at 960 × 540
   in **Play**. The middle sphere has a
   narrow bright reflection. The right one has a broader, dimmer
   reflection. Check the red tile at top left and the fine checkerboard
   below the gray row.
2. Hold **Right** to see the reflections
   move across the surfaces and the spheres overlap. The single-sided
   chart disappears from behind. Press **F5** again to reset.
3. Follow the [capture and export instructions](../examples/mesh_viewer/README.md#compare-reference-images)
   for numeric checks. See the [lighting contract](specification.md#physically-based-rendering)
   and [mipmap measurements](benchmarks/2026-12-28-pbr.md).

Keep `desktop-reference.omesh` beside the standalone game. Restart it
after rebuilding a texture. The editor watches the selected GLB.
The browser still needs only `index.html` and `olivia.wasm`.

## Reload a Blender edit during Play

Use Blender 5.3.1 and the [desktop build tools](#build-and-test-on-windows)
with Node.js 22.2 or newer. From the Olivia root in Developer PowerShell,
start with a fresh copy of the viewer. To edit the copper finish instead
of the arrow, add `-DVIEWER_PBR=ON` to the configure command.

```powershell
New-Item -ItemType Directory -Force build/008 | Out-Null
Copy-Item examples/mesh_viewer build/008/viewer -Recurse
cmake -S build/008/viewer -B build/008/editor -G Ninja "-DOLIVIA_ROOT=$PWD" -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOLIVIA_BUILD_EDITOR=ON
cmake --build build/008/editor
./build/008/editor/olivia_editor.exe build/008/editor
```

1. Press **F5**, orbit slightly with **Right** and release it.
2. In Blender, open `build/008/viewer/marker.blend` or, for PBR,
   `build/008/viewer/reference.blend`. Follow the
   [export instructions](../examples/mesh_viewer/README.md#export-to-a-running-editor)
   to run [the script](../tools/blender.py). In the **3D Viewport**, press
   **N** to open the sidebar. Select [**Olivia**](auto-export.png), check the destination
   and enable **Auto Export on Save**. Shorten the tab or increase
   roughness, then press **Ctrl+S**.
3. Check that the edit appears at the current angle. The terminal shows
   one `.omesh` build and `Asset Play` with the camera pose. Continue
   moving. Press **F5** to restore the front view with the edit.

The option starts off and applies to this file until you load another
file, reopen it or save under a new path. You can still choose **File >
Export > Export to Olivia** in **Object Mode**. In Blender's own preview,
click **Refresh** to see the export.

Keep the compiler environment available. A rejected export or build
leaves the last working scene visible. Fix the reported error and
save again. See the [editor contract](specification.md#editor) and
[save and reload timings](benchmarks/2026-12-28-save.md). For a repeatable
failure and retry check in a scratch project, run
[`./tests/reload.ps1`](../tests/reload.ps1) from the same directory in
Developer PowerShell 7. Expect `Passed asset rollback, retry and supersession in Play`.

## Arrange the editor panels

Start a [viewer with a scene](#edit-and-save-a-scene). In **Edit**, select
an object in the **Outliner** on the left. Change its position in the
**Inspector** on the right and watch the **Viewport** in the center.
The **Content Browser** shows the project's assets below.

![Olivia Editor with Marker selected in the Outliner, the game between the side panels and seven assets below](workspace.png)

1. Drag a panel by its title. Release over another panel to swap their
   positions. The green outline previews the destination. Release outside
   the window to leave both panels in place.
2. Drag the divider between panels to resize them. If the window is too
   small for the open panels, enlarge it or hide a panel from the toolbar.
3. Click **x** to close any panel, including the **Viewport**. Click
   its name in the toolbar to reopen it. You can close every panel.
   Click **Reset** to restore the initial layout and keep your edits.
4. Click **Play F5** or press **F5** to run the game in the entire
   window. Press **F5** to return to your layout. Closing the editor
   resets the layout and discards unsaved scene edits.

In a project without a scene, the **Outliner** identifies the triangle
or mesh and the **Inspector** is unavailable. In the minimal game,
drag the triangle directly in the **Viewport**.

## Browse project assets

1. Start the [mesh viewer in Olivia Editor](#orbit-a-blender-mesh).
   In the **Content Browser**, look for `desktop-marker.omesh`,
   `marker.oscene`, `marker.blend` and `marker.glb`. You can also see the
   reference art in the same project even when the game uses the marker.
2. Hover to check a path, or click the panel title and press **Tab**.
   The path appears below the list. Use **Next**
   and **Prev** for projects with more than eight assets. Click once or
   press **Enter** on a focused row to open it in Blender.
3. Press **F3** to hide the browser. Reopen it to pick up new files.
   **F2** toggles the inspector independently in a project with a scene.

If the browser reports a read error, check access to the project folders
and reconfigure the editor build to regenerate its
[catalog](specification.md#content-browser).

### Open an asset in Blender

Use a trusted project. You can browse without Blender. For editing,
install Blender 5.3.1 before configuring the editor or set
`OLIVIA_BLENDER` to the absolute executable path before launching the
editor or launcher. In PowerShell, for example, run

```powershell
$env:OLIVIA_BLENDER = 'C:\Program Files\Blender Foundation\Blender 5.3\blender.exe'
```

On Linux, use `export OLIVIA_BLENDER=/usr/bin/blender` if that is your
installation path. If you see **Cannot start Blender**, check that path
and restart the editor.

1. Build and open a [viewer copy with a scene](#edit-and-save-a-scene).
   In **Edit**, click `desktop-marker.omesh`. Blender
   opens `marker.blend` with the Olivia exporter. Follow the
   [export steps](#reload-a-blender-edit-during-play) to update the mesh.
   If the source is missing, Blender imports the GLB. Save that import as a
   new `.blend` beside the GLB with the same stem before exporting.
2. Return to the editor. Save any unsaved inspector changes before
   clicking `marker.oscene`. A separate Blender session opens with
   **Root**, **Offset** and **Marker**. In **Object Mode**, select
   **Marker** and press **G**, **X**, **0.1**, **Enter**.
3. Press **N** in the 3D Viewport. Under **Olivia**, click **Save Scene**
   to write the placement to the project's `.oscene`. The scene tool
   saves positions, uniform scales, names and parents. Edit geometry
   through the mesh row. Blender's **Ctrl+S** saves a separate `.blend`
   and disables scene saving for that session.
4. Reopen the project in Olivia Editor. In the **Inspector**, check that
   **Marker** has local X of 0.10 m. If the inspector reports
   **File changed**, note your pending values before closing, reopen
   the project and reapply the edits you want to keep.

## Edit and save a scene

Use a fresh viewer copy so you can keep the original art and placement
for comparison. From the Olivia root in Developer PowerShell with the
[desktop tools](#build-and-test-on-windows) and Node.js 22.2 or newer,
enable scenes and build both the game and editor.

```powershell
New-Item -ItemType Directory -Force build/009 | Out-Null
Copy-Item examples/mesh_viewer build/009/viewer -Recurse
cmake -S build/009/viewer -B build/009/editor -G Ninja "-DOLIVIA_ROOT=$PWD" -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release -DOLIVIA_BUILD_EDITOR=ON -DVIEWER_SCENE=ON
cmake --build build/009/editor
ctest --test-dir build/009/editor --output-on-failure --no-tests=error
./build/009/editor/olivia_editor.exe build/009/editor
```

Expect twelve passing tests, including `olivia_scene`, `olivia_session`,
`olivia_ui` and `olivia_panel`. At the initial 960 × 540 window size,
the arrow starts in the middle of a blue plaque about 130 pixels wide.

1. In **Edit**, select **Marker** in the **Outliner**.
   Click **+** beside **X** twice. Both local and world X should read 0.10 m.
2. Open **Parent** and choose **Offset**. The marker moves under the
   group in the tree. Local X stays at 0.10 m and world X becomes 0.30 m.
3. Select **Offset** and click **−** beside **Scale** ten times to reach
   0.50. Select **Marker** again. World X now reads 0.25 m. The plaque
   should shrink and move right of the center of the **Viewport**.
4. Press **F5** to orbit in **Play**, then **F5** to return to **Edit**.
   Check that the panel still shows **Unsaved**. Click **Save** and
   wait for **Saved** before closing. Closing discards unsaved changes.
5. Repeat the editor launch command. Check that **Marker** still appears
   under **Offset** with local X of 0.10 m and world X of 0.25 m.

**Save** writes `build/009/viewer/marker.oscene`. If **Save failed**
appears, check the terminal for the path, release any lock and click
**Save** again. Keep the editor open until the retry succeeds.
Close it, then run the following commands. The first build copies the
scene without relinking. The game should open on the same view.

```powershell
cmake --build build/009/editor --target olivia --verbose
./build/009/editor/olivia.exe
```

For distribution keep `marker.oscene` and `desktop-marker.omesh` beside
the executable. See the [viewer guide](../examples/mesh_viewer/README.md#package-an-edited-scene)
for the web and PBR builds, the [scene format](specification.md#persistent-scenes)
for limits and the [measurements](benchmarks/2026-12-28-scenes.md) for costs.

## Edit a game screen in C23

Use a new copy of the viewer and the [Windows tools](#build-and-test-on-windows)
with Node.js 22.2 or newer. Run these commands from the Olivia root
in Developer PowerShell. The last command checks the screen and clicks
the center of button 3 without opening a window.

```powershell
New-Item -ItemType Directory -Force build/012 | Out-Null
Copy-Item examples/mesh_viewer build/012/viewer -Recurse
cmake -S build/012/viewer -B build/012/editor -G Ninja "-DOLIVIA_ROOT=$PWD" -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release -DOLIVIA_BUILD_EDITOR=ON -DVIEWER_SCENE=ON -DVIEWER_UI=ON
cmake --build build/012/editor
ctest --test-dir build/012/editor --output-on-failure --no-tests=error
./build/012/editor/olivia_ui_check.exe 960 540 3
```

Expect thirteen passing tests. Look for `clicked=3 action=1`, **Azimuth
0.00** and **Reset view**. Omit the last argument to dump each control's
ID, text, bounds, clip, focus and action without clicking. Try 480 × 270
to check a smaller viewport.

![Game HUD with azimuth at zero and Reset view above the marker](hud.png)

1. Run `./build/012/editor/olivia_editor.exe build/012/editor`.
   Edit the marker in the inspector. Press **F5**, orbit with **Right** and
   release the key. The game shows the current azimuth in degrees.
2. In the copy of [hud.c](../examples/mesh_viewer/hud.c), move the
   entire `HUD_RESET` initializer above `HUD_ANGLE` and rename its label
   to `"Center"`. Keep its ID and action. Add `HUD_HEIGHT = 4` to the
   first enum and append this node inside the `hud` array.

   ```c
   {.id = HUD_HEIGHT, .parent = HUD_ROOT, .kind = UI_NUMBER,
    .label = "Elevation", .value = VIEW_ELEVATION, .align = UI_CENTER},
   ```

3. Save the file. Expect **Center** above both angles at the same camera
   pose. Use **Tab** and **Enter** or click **Center**. Both angles
   return to zero. Press **F5** to check the unsaved inspector edit.
4. Close the editor before rebuilding its directory. Repeat the build,
   test and screen check above. Button 3 now starts at (22, 22) and ID 4
   reads **Elevation 0.00**. Launch `./build/012/editor/olivia.exe` to try
   the linked game.

For the browser, run these commands from the same directory with the
[Wasm tools](#build-and-run-on-the-web). Expect two tests. Open the
[viewer](http://127.0.0.1:8153/), orbit and reset. Stop the server with
**Ctrl+C**.

```powershell
cmake -S build/012/viewer -B build/012/web -G Ninja "-DOLIVIA_ROOT=$PWD" --toolchain "$PWD/cmake/wasm32.cmake" -DCMAKE_BUILD_TYPE=Release -DVIEWER_SCENE=ON -DVIEWER_UI=ON
cmake --build build/012/web
ctest --test-dir build/012/web --output-on-failure --no-tests=error
node tools/serve.mjs build/012/web
```

See the [screen contract](specification.md#shared-gui) for limits and
the [GUI measurements](benchmarks/2026-12-28-ui.md) for performance.

## Preview Olivia in Blender

Use Blender 5.3.1, Node.js 22.2 or newer and the
[desktop build tools](#build-and-test-on-windows). In Developer PowerShell
at the Olivia root, start with a new viewer copy. Keep the same environment
for Blender so it can run CMake and the compiler.

```powershell
New-Item -ItemType Directory -Force build/010 | Out-Null
Copy-Item examples/mesh_viewer build/010/viewer -Recurse
cmake -S build/010/viewer -B build/010/editor -G Ninja "-DOLIVIA_ROOT=$PWD" -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release -DOLIVIA_BUILD_EDITOR=ON -DVIEWER_SCENE=ON -DVIEWER_PBR=ON
cmake --build build/010/editor
$blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'
& $blender --disable-autoexec build/010/viewer/reference.blend --python "$PWD/tools/blender.py"
```

1. Open **Render Properties** and set **Render Engine** to **Olivia**.
   Switch the **3D Viewport** to **Rendered**. Hide overlays and gizmos.
2. In **Olivia Preview**, select the absolute path to `build/010/editor`
   under **Build Directory**. Choose only a trusted build because
   **Refresh** runs its build commands and executable. Select **Release**
   and click **Refresh**. The first refresh builds the preview tool.
3. Look for a narrow highlight on the middle sphere, a broader one
   on the right and a red tile at the upper left of the chart.
   The image stays centered and scales down to fit. Use a viewport at
   least 960 × 540 pixels for the full resolution.

![Olivia Preview and the PBR scene in Blender's Rendered viewport](preview.png)

4. From another Developer PowerShell at the root, run
   `./build/010/editor/olivia.exe`. Close it, then run
   `./build/010/editor/olivia_editor.exe build/010/editor`. Press **F5**
   to use the full window. Compare both initial views with Blender.
5. Close the editor. In Blender, change **Polished copper** roughness
   from 0.25 to 0.75. Choose **File > Export > Export to Olivia** in
   Object Mode, then click **Refresh**. Reopen the game and editor.
   The middle reflection should broaden in all three views.

The preview shows the last successful export and the saved placement
from the viewer's front camera. To run the editor during refresh, configure
a second build directory for Blender from the same copy. See the
[capture and retry checks](../examples/mesh_viewer/README.md#check-the-blender-viewport),
[preview contract](specification.md#blender-viewport-preview) and
[timings](benchmarks/2026-12-28-preview.md).

## Rebuild one asset

After [exporting the marker](../examples/mesh_viewer/README.md), run
`cmake --build build/006/editor --target olivia --verbose`. A change
to just the mesh regenerates `desktop-marker.omesh` without compiling
or linking the game. For desktop distribution keep that file beside
`olivia.exe` or `olivia` and restart the game. Close the editor before
building in its directory. For the web, rebuild
`build/006/web` and deploy just `index.html` and `olivia.wasm`.

To see the difference without opening Blender, run the
[two-asset check](../examples/mesh_viewer/README.md#compare-two-standalone-builds).
It shortens the arrow's tab in a copy and prints two directories
containing identical executables and different meshes. See the
[measurements](benchmarks/2026-12-28-assets.md) for build and rendering costs.

## Manage games in Olivia Launcher

Build the launcher once from the Olivia repository root. Keep this checkout
and the compiler environment available when you run it. Use the
[Windows tools](#build-and-test-on-windows) in Developer PowerShell.

```powershell
cmake -S . -B build/013-ninja -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release -DOLIVIA_BUILD_LAUNCHER=ON
cmake --build build/013-ninja
ctest --test-dir build/013-ninja --output-on-failure --no-tests=error
.\build\013-ninja\olivia_launcher.exe
```

On Linux, add `pkg-config` and the GTK 3.24, Cairo and Pango development
files to the [Linux setup](#build-and-test-on-linux). Run
`xdg-desktop-portal` with a FileChooser v3 or newer backend.
Use the same CMake and CTest commands in a Linux checkout and start
`./build/013-ninja/olivia_launcher`.
The Linux launcher has been cross-compiled only.

Expect three passing tests, `olivia_game`, `olivia_launcher` and
`olivia_launcher_screen`. Both desktop launchers use the
[same C23 screen](../src/launcher/screen.c). Try it in a local folder
where you can create a test game.

1. Click **Choose projects folder…** and select the folder in the system
   dialog. Canceling keeps the current folder and selection. If the
   dialog is unavailable, start Windows Explorer or enable the Linux
   portal and its desktop backend, then try the button again.
2. Enter `Meu Jogo` in **New project**, check **Destination** and click
   **Create**. The project list selects the new copy of the minimal game.
   Choose a shorter name or a different folder if the destination is
   too long or already exists.
3. Click **Open**. Watch the build output for `Opened Edit`. Press **F5**
   in the editor and hold **Right** to move the triangle. Press **F5**
   again to stop. Close the editor before managing more projects.
4. Restart Olivia Launcher. Select the game with the mouse or arrow
   keys, check **Selection** and click **Open** to reuse its build.
   If a build fails, fix the reported error and click **Retry**.

Only open projects you trust. Opening runs build scripts and native code.
To open an older game, click **Open existing…** and choose the source
folder containing `CMakeLists.txt`. For the [mesh viewer](#orbit-a-blender-mesh),
keep Node.js on your path. Confirm **Trust and open** after checking the
path. The launcher leaves the source in place. Choose its parent as the
projects folder to see it in the list. To run the editor directly, follow
the [command-line instructions](#open-an-independent-game-in-the-editor).

**Delete project…** moves the entire selected folder, including your
edits, to the system trash. Try it only on a disposable project. Check
the full path and choose **Move to trash** or the default **Cancel**.
If the button is unavailable, check that you created or successfully
opened the game and that its volume supports trash. Restore the folder
in the desktop trash and return to the launcher to refresh the list.

On Windows, settings live in `%LOCALAPPDATA%\Olivia\Launcher` and builds
in its `build` subfolder. Linux defaults to `~/.config/olivia` and
`~/.cache/olivia`. To recover from a stale cache, close all editors and
launchers. Find the build directory whose `olivia-source` file names your
project. Move that directory aside and reopen the project.
See the [launcher contract](specification.md#project-launcher) for directory
identity, trust and path limits.

### Navigate the launcher by keyboard

Use **Tab** and **Shift+Tab** to move the blue focus highlight.
In **New project**, type `Ação` or paste a name with **Ctrl+V**.
Check **Destination** and press **Enter** to create the game. In the list,
use the arrow keys or **Page Down** to select a game. The selected row
turns green. Press **Enter** to open it.

Focus a long path and press **End** to see the final folder name.
In the log, use **Page Up** to read earlier output while a build runs,
**Shift** with the wheel to scroll sideways and **Ctrl+End** to follow
new output again.

### Test the Olivia UI launcher screen without a window

After the build above, run this command from the repository root.

```sh
ctest --test-dir build/013-ninja -R '^olivia_launcher_screen$' --output-on-failure --no-tests=error
```

Expect one passing test. It drives the [shared C23 screen](../src/launcher/screen.c)
and project controller through key, text, pointer and timer events. It
creates `Ação` in an isolated folder, selects projects beyond row 128
and checks the recorded drawing commands and build output. The
[test substitutes](../tests/launcher_fixture.c) handle dialogs, trash and
subprocesses. See the [screen contract](specification.md#launcher-screen)
for focus, editing and scrolling behavior.

### Test the Windows launcher executable

Run this separate test in PowerShell 7 from the repository root.
It sends keys and UTF-16 text to a hidden window with isolated settings.
Expect a passing message and the location of a new project under `build/`.

```powershell
./tests/launcher_window.ps1 -Binary ./build/013-ninja/olivia_launcher.exe
```

## Open an independent game in the editor

Use a trusted checkout and a separate build directory per project. Run
these commands from Olivia in Developer PowerShell with Clang, Ninja and
the SDK available. Choose a new destination for the copy.

```powershell
$game = Join-Path $env:TEMP "my-olivia-game"
Copy-Item examples/minimal_game $game -Recurse
cmake -S $game -B build/my-editor -G Ninja "-DOLIVIA_ROOT=$pwd" -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=RelWithDebInfo -DOLIVIA_BUILD_EDITOR=ON
cmake --build build/my-editor
ctest --test-dir build/my-editor --output-on-failure --no-tests=error
.\build\my-editor\olivia_editor.exe build/my-editor
```

Expect seven passing tests, `olivia_game`, `olivia_session`, `olivia_dock`, `olivia_workspace`,
`olivia_catalog`, `olivia_browser` and `olivia_blender`. On Linux,
use the same CMake options with absolute paths to the game and Olivia,
then run `./build/my-editor/olivia_editor build/my-editor`. From either system
you can also configure the bundled example with `-S .` and omit
`OLIVIA_ROOT`. Pass the configured build directory to the editor. Use
the same configuration and native ABI for editor and project.

1. Drag the triangle left in **Edit**. Look for **Selected** in the title.
2. Press **F5**. In **Play**, hold **Right**. Have an agent change
   `const int speed = 1;` to `const int speed = 2;` in the copy of
   `game.c` and save while you move. Reverse direction at an edge.
3. Check the terminal for `Reloaded Play` and the new speed. Introduce
   a syntax error, check that movement continues, then fix and save again.
4. Press **F5** to restore the edited position. Restore speed 1 for the
   sample tests. Edits to the position last until you close the window.

To try the camera instead, copy `examples/mesh_viewer` to a fresh path
and follow the same build steps with a new build directory and Node.js
22.2 or newer.
Expect the two additional mesh tests above. Skip dragging.
Changing `speed` to 2 doubles orbit speed and keeps your pose. You can
also [reload geometry](#reload-a-blender-edit-during-play) in the same session.

For deployment, configure the same project in a new directory without
`OLIVIA_BUILD_EDITOR`. For WebAssembly use the absolute path to Olivia's
`cmake/wasm32.cmake` with `--toolchain`. See the [module contract](specification.md#game-projects-and-module-contract)
and [measurements](benchmarks/2026-12-28-editor.md).

## Check behavior and performance

- Read the [specification](specification.md) for hardware requirements,
  timing, input, build options and test coverage.
- See the [benchmark reports](benchmarks/README.md) for build, startup
  and frame measurements, including how to reproduce them.
- Use the [C23 task log](tasks/README.md) to find completed work and its
  verification results.
- Follow the [roadmap](roadmap.md) for the delivery sequence and the
  implementation plans for [Task 004](plans/004.md), [Task 005](plans/005.md),
  [Task 006](plans/006.md), [Task 007](plans/007.md), [Task 008](plans/008.md),
  [Task 009](plans/009.md), [Task 010](plans/010.md) and [Task 011](plans/011.md).
  [Task 012](plans/012.md) covers the shared C23 GUI.
  [Task 013](plans/013.md) covers the desktop project launcher.
  [Task 014](plans/014.md) covers its shared screen and
  [Task 015](plans/015.md) covers desktop integration.
  [Task 016](plans/016.md) covers the editor's Content Browser.
  [Task 017](plans/017.md) covers opening assets in Blender.
  [Task 018](plans/018.md) covers the editor docking model. Run
  `ctest --test-dir build/my-editor -R '^olivia_dock$' --output-on-failure --no-tests=error`
  after the [editor build](#open-an-independent-game-in-the-editor)
  to check panel movement and resizing without a window.
  [Task 019](plans/019.md) covers the [editor workspace](#arrange-the-editor-panels).
