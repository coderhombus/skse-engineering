# Build and CI

The reference projects build with xmake, powerof3's CommonLibSSE as a git submodule, and GitHub
Actions on Windows. Files: `examples/build/xmake.lua`, `examples/build/xmake-rules.lua`,
`examples/build/build.yml`, `examples/build/.clang-format`, `examples/build/.clangd`,
`examples/build/gitignore`. Many mods use CMake + vcpkg with CommonLibSSE-NG instead. The
principles below apply to both. The files are xmake-specific.

## Contents

- Principles
- xmake layout
- Dependencies and reproducibility
- Warnings
- Output and deployment
- CI
- Editor support
- CMake + vcpkg projects

## Principles

- **One command builds the plugin**, and one more builds and runs the tests.
- **Reproducible**: dependency versions are pinned (submodule commits, a committed lock file),
  so a build today and in a year resolve the same code.
- **The build reflects what is supported**: no build branches for runtimes the mod doesn't
  support. Both projects removed their SE and VR branches when they became AE-only. A mod that
  supports several runtimes keeps the branches it needs.
- **CI builds what users get and runs the tests** on every pull request and release tag.
- **Nothing machine-specific in the repository**: no absolute paths to someone's mod folder in
  scripts that run by default. EquipLoad's `build.ps1` keeps its deployment copy commented
  out, with a note to set your own folder.

## xmake layout

`examples/build/xmake.lua`:

```lua
includes("lib/commonlibsse")          -- CommonLib as a submodule
includes("extern/styyx-utils")        -- other source dependencies

local mod_name = "my-mod"  -- DLL name; also the FUCK plugin name (src/plugin-info.h)

set_languages("c++23")
set_warnings("allextra")
add_rules("mode.debug", "mode.releasedbg")
set_defaultmode("releasedbg")
set_policy("package.requires_lock", true)

set_config("skyrim_ae", true)  -- what this mod supports; the exact runtime is enforced at load

add_requires("toml11")
add_requires("doctest")

target(mod_name)                       -- the plugin
    add_rules("skse-template.plugin", {name = mod_name, author = "...", description = "..."})
    add_files("src/**.cpp")
    set_pcxxheader("src/pch.h")

target("my-mod-tests")                 -- engine-independent tests, not built by default
    set_kind("binary")
    set_default(false)
    add_packages("toml11", "doctest")
    add_files("tests/*.cpp", "src/config/*.cpp")
    add_defines("MY_MOD_SOURCE_DIR=\"" .. os.projectdir():gsub("\\", "/") .. "\"")
```

`xmake-rules.lua` is the plugin rule from the CommonLib xmake template. It generates
`SKSEPlugin_Version` (name, author, `UsesAddressLibrary`, `CompatibleVersions`) and the
`.rc` version resource. Keep `CompatibleVersions` in line with `kSupportedRuntimes` in
`plugin-info.h`.

The DLL name appears in `xmake.lua` and in `plugin-info.h` (`kName`, used by the menu
framework). A comment at each place names the other.

## Dependencies and reproducibility

- **Source dependencies as git submodules** (`lib/commonlibsse`, `extern/<lib>`) pinned to a
  commit. Update them deliberately, in their own commit, with a note on why.
- **Packages through xmake** (`add_requires`), with `set_policy("package.requires_lock", true)`.
  xmake writes `xmake-requires.lock` on the first configure. **Commit it.** EquipLoad does;
  Exhausting Combat enables the policy but doesn't commit the file, so its package versions
  still float.
- **Optional components** of a dependency (StyyxUtils' hook helpers, FUCK support) are
  switched on explicitly (`set_config("use-hook-utils", true)`), so it's visible what is used.
- Third-party code is read-only (`cpp-conventions.md`, "Third-party headers").
- Unused dependencies are removed (EquipLoad dropped the TrueHUD API and an unused utility
  folder).

## Warnings

- `set_warnings("allextra")` for everything.
- An opt-in **`--werror`** option (`xmake f --werror=y`) adds `/WX` for the project's own sources,
  with dependency headers included through `<...>` compiled as external at warning level 0:

```lua
option("werror")
    set_default(false)
    set_showmenu(true)
    set_description("Treat warnings in this project's sources as errors")
option_end()
...
    add_options("werror")
    if has_config("werror") then
        add_cxflags("/WX", "/external:anglebrackets", "/external:W0", {tools = {"cl", "clang_cl"}})
    end
```

It's off by default so a newer compiler's new warning doesn't break a user's local build.
Turn it on in CI once the code is clean.

## Output and deployment

- The plugin builds to `build/`. An `after_build` step copies the DLL, the PDB and the release
  files (`release/**.toml`) into `Distr/SKSE/Plugins`, which mirrors the game's `Data` folder
  and is what CI uploads.
- `release/` holds the files shipped next to the DLL: the generated config file, and any JSON
  or translations.
- Copying to a mod manager folder is a personal step: a commented-out line in a local script,
  or an environment variable. Never on by default.

## CI

`examples/build/build.yml` (GitHub Actions):

- **Triggers**: `workflow_dispatch`, `pull_request`, and tags `v*`. Not every push, since
  day-to-day iteration is faster locally and CommonLib builds take a while.
- **Runner**: `windows-2022`, checkout with `submodules: recursive`.
- **xmake setup with caches** keyed on what invalidates them: the build cache on `xmake.lua`,
  `xmake-rules.lua` and CommonLib's sources; the package cache on `xmake.lua`, the lock file and
  CommonLib's `xmake.lua`. CommonLib dominates build time and changes only with its submodule.
- **Steps**: configure (`xmake f -m releasedbg -y`), build the plugin, build and run the tests,
  upload `Distr` as the artifact.

## Editor support

- `add_rules("plugin.compile_commands.autoupdate", {outputdir = ".vscode"})` keeps
  `compile_commands.json` current for clangd, CLion and VS Code. `.clangd` points at it.
- A Visual Studio solution on demand (`xmake project -k vsxmake`) rather than regenerated on
  every build.
- `.gitignore`: build outputs, `Distr/`, IDE folders, generated `compile_commands.json`.

## CMake + vcpkg projects

Most CommonLibSSE-NG templates use CMake presets and a vcpkg manifest. The same principles map
directly:

| Principle | xmake | CMake + vcpkg |
| --- | --- | --- |
| Pinned packages | `xmake-requires.lock` | `vcpkg.json` with a `builtin-baseline` (and overrides) |
| Test target not built by default | `set_default(false)` | `option(BUILD_TESTS ...)` or a separate preset; `ctest` to run |
| Source dir for the drift test | `add_defines("..._SOURCE_DIR=...")` | `target_compile_definitions(... PRIVATE ..._SOURCE_DIR="${CMAKE_SOURCE_DIR}")` |
| Opt-in warnings as errors | `option("werror")` | `option(WERROR ...)` and `COMPILE_WARNING_AS_ERROR` |
| Copy to output folder | `after_build` | `add_custom_command(TARGET ... POST_BUILD ...)` |

Don't migrate a working build system to the other one without a concrete reason and the owner's
agreement.
