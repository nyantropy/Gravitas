# Gravitas engine agent instructions

## Scope and documentation

This repository owns the reusable C++20 Gravitas engine. Read
[GravitasAPI.md](GravitasAPI.md) for supported consumer APIs, ownership, execution
order, errors and examples. It is the single maintained human-facing technical
reference; this file holds agent operating instructions. Update the relevant API
section whenever a public surface or behavioral contract changes. Do not create
architecture documents, per-feature documentation trees, proposal/task records
or extra instruction files.

Preserved READMEs can contain historical links. Use this file and `GravitasAPI.md`
for current technical contracts; do not rewrite a human README automatically.

Do not edit human-owned READMEs, design documents, asset/fixture notes or vendor
documentation. Preserve resources unless the user requests the exact removal.
Do not delete a human document to reach a file-count target. In a DungeonCrawler
checkout this repository is `engine/`, and its production tree is `engine/engine/`
relative to the game root. Commands/paths below are relative to this repository.

## Engineering principles

Readability and maintainability are acceptance criteria. Keep business rules
and important decisions visible at a glance, close to the data they govern.

- Fix the root cause in the narrowest responsible code path. Identify the owner
  before editing and touch as few files as necessary. Changes spanning modules
  need a clear architectural reason. Leave unrelated code and formatting alone.
- Follow local conventions. Prefer explicit control flow and shallow call chains.
  Avoid boilerplate, clever expressions and defensive branches without a concrete
  failure mode.
- Reuse existing functionality and the standard library. Add a dependency only
  when neither can reasonably solve the problem. Avoid speculative features,
  configuration options, extension points and infrastructure.

### Cleanup and compatibility

- Support one current version per serialized format. Change the writer, readers,
  editor and owned content together. Convert authored files once and regenerate
  derived assets from source. Reject unsupported versions explicitly.
- Preserve distinct public operations even without a current caller. Preserve
  supported behavior, resources and integration contracts unless the task replaces them.
- Remove obsolete code within the changed path, including unused functions, dead
  branches, redundant fallbacks, temporary debug output and superseded
  implementations. Preserve existing comments, human documents and assets.
- Remove compatibility-only aliases, forwarding headers, legacy entry points,
  historical readers, migration paths and redundant wrappers.
  Do not maintain parallel implementations for hypothetical consumers.
- Correct or revert the cause of a regression promptly. Never hide failures with
  silent fallbacks or layers of workarounds.

### Responsibility and data flow

- Group code by feature within its owning module. Keep a feature's components,
  simulation, presentation and integration together in its directory where
  their dependencies allow. Use local subdirectories or separate targets to
  preserve public and private boundaries and headless builds. Keep code that
  belongs to another capability in that capability's module.
- Give each class, module and subsystem one clear responsibility. Shared code
  depends only on lower-level primitives and its own domain concepts. Keep
  higher-level policy with the caller that owns it.
- Pass only what the receiver needs. Keep identity mapping, persistence,
  presentation, diagnostics and lifecycle bookkeeping with their owners. Avoid
  passing entire contexts, service collections, unrelated IDs or callbacks
  through intermediate layers.
- If a change requires knowledge of another module's internals, reconsider the
  boundary. Use an existing public operation, caller-side translation, a semantic
  event or a small explicit interface. Avoid circular dependencies, catch-all
  managers and moving code into shared locations just to make a dependency work.

## Source layers and public API

Gravitas owns reusable engine functionality. Applications own their rules,
content, identifiers, configuration defaults, persistence schemas and file
policies. Keep application-specific decisions out of engine capabilities.

- `engine/core/`: feature-neutral ECS, scenes/resources, events/commands, input,
  math, paths, JSON, time, execution-selection mechanisms and generic module hooks.
- `engine/modules/`: capabilities such as transform, model/assets, animation,
  physics, rendering, UI, narrative, diagnostics and tools. Each owns its contracts
  and implementation, including any capability-local runtime code.
- `engine/runtime/`: `GravitasEngine`, startup/platform/loop and coordinated
  execution policy across installed capabilities.
- `tools/assetc/` owns the offline C++ cooker. Keep `presets/tooling/` independent
  of application scenes and assets. Use discovery for initial previews and keep
  targeted presets in the consuming application.
  `cmake/` holds platform dependency setup. The old test/benchmark
  suites and validation applications are retired.
- `external/` is vendor-owned. Assets and GLSL/SPIR-V live under `resources/` and
  `shaders/`; do not change them incidentally during cleanup.

Dependencies point runtime → modules/core and modules → core or another explicit
capability contract. Core never depends on modules/runtime; modules never depend
on runtime or an application. Keep concrete feature names/execution recipes out
of core. Keep feature bookkeeping out of unrelated core systems and descriptors.

### Module encapsulation

Other modules and applications must use each module exclusively through its
supported public interface. If an operation is missing, extend the owning
module's public contract and paired implementation. Update `GravitasAPI.md` in
the same change. Never bypass the interface with relative includes, private
headers, direct inclusion of implementation sources or internal registry access.

Enforce visibility through header placement, public declarations and CMake
`PUBLIC`/`PRIVATE` dependencies. Link the narrowest capability the caller needs.
Leaf targets own exported include directories. Do not export parent source
roots, private paths or implementation dependencies, or use aggregate links to
hide an upward edge. Review API changes directly. Do not restore source-scanning
layer checks, permission manifests or generated target graphs.

The public API exposes operations, authored values, observations and owned
results. Keep GPU companions, backend handles, queues, cache registries, command
draining, result completion and tool control private. Applications author
descriptors and transforms. Rendering owns matrix generation, extraction, upload
and fenced GPU lifetime.
Use authoritative versions and dirty queues to avoid repeated work, unnecessary
resource reconstruction and redundant synchronization. World clear/destruction owns
cache teardown, including preview/CPU-only worlds; do not require consumer cleanup
of internal registries. Frame services are borrowed only for the current call.
Keep Vulkan creation, binding, uploads and destruction local to backend/resource
owners. Declare frame-graph reads, writes and layout changes accurately. Avoid
per-frame allocations unless bounded and justified. Do not move those details
into application-facing descriptors to simplify a renderer change.

Do not add universal facades, general service containers or duplicate APIs for
hypothetical consumers. Preserve headless and reduced configurations so each
capability remains usable wherever its dependencies permit. Full
`GravitasEngine` composition currently requires rendering, Vulkan, physics, debug
draw and tools; reduced configurations expose available leaf APIs instead.

### Cross-feature contracts

- Scenes own their worlds and scene resources; host sessions outlive scenes.
  Validate scene IDs before destructive teardown. Transition payloads own values;
  destination `onLoad` borrows them only for that call. No load-failure rollback
  is promised after teardown. Direct isolated scene destruction does not call
  virtual `onUnload`; the runtime coordinates unload/reset.
- ECS events dispatch synchronously on the engine thread; retain subscription
  tokens for the intended lifetime. Entity identities stay in their live world.
- Fixed-step simulation owns authoritative mechanics; controllers own frame
  presentation/input/tooling. Preserve registration order and command-flush
  boundaries. Simulation input edges remain latched until a fixed tick consumes
  them; controller edges are frame-local. Fixed timestep alone is not universal
  deterministic physics.
- Transform writers precede resolution and consumers. Physics owns body simulation
  and collision processing and resolves before collision queries. Authoritative
  versions drive renderer synchronization.
- Asset modules own loading, validation, conversion and cooking.
- Model handles retain immutable content; instances own independent playback and
  world-scoped materials. Clip references require their originating resource.
  Keep rigid and skinned animation on the same hierarchy, clip and pose path.
  Use one v2 .gmodel format for hierarchical and animated bundles. Keep flat
  static and collision geometry in .gmesh. Never silently discard animation data.
- Headless dialogue remains independent of VN/UI. UI owns retained state and
  widget behavior. Acquire fonts and textures through `IUiResourceProvider`.
  Keep backend allocation private. Destroy retained borrowers before scene-owned data.
- Commands are enqueue-only to consumers. Rendering requests drain before render;
  lifecycle/pause/quit afterward. Graphics receipts own const observations across
  scenes without retaining services; only private completion code changes them.
  Submission, saved preference and applied result remain separate.
- Tools use public labels/visibility/camera handoff. Selection/gizmos/previews
  remain private. Read-only diagnostics never determine application mechanics.
- Keep water shapes, validation and geometry in composition's CPU library.
  Share realization between runtime and editors. Keep gestures in tools and
  leave traversal, placement rules and any surrounding scenery to the host.

VN playback belongs to `gravitas_vn_runtime`, which links core and remains usable
without rendering/UI. `gravitas_vn_frontend` owns concrete VN widgets, compositions,
mounts and UI identities; its implementation include directory is PRIVATE.
`gravitas_visualnovel` combines them through `VNSystem.h`. The system passes owned
`VNPresentationState` values to its private frontend and accepts semantic choices;
the frontend must not include or retain `VNRuntime`. Keep UI objects out of the
system header. Public UI skin/layout configuration and `VNFrontendStateComponent`
extension slots remain deliberate UI contracts for presentation coordinators.
Use paired headers/sources for changed implementation and `VNSystem.h` for integration. Keep headless dialogue independent.
The VN system resolves live bindings with core's `formatInputTrigger` and supplies
owned prompt presentation values. The frontend never retains input services or advances
dialogue itself. Show the passive prompt only after text reveal when continuation
is available; choices, automatic waits and non-advanceable interaction feedback
must hide it. Keep prompt placement/skin/captions configurable through the public
VN API; do not add game action names, assets or settings-file policy to the engine.

## C++ standards

- Use C++20, four-space indentation, Allman braces and clear early returns.
  Use `const` wherever mutation is unnecessary.
- Pair declarations and implementations in neighboring `.h` and `.cpp` files
  under the owning feature. Do not introduce header-only implementations,
  expand legacy `.hpp` implementations or create separate include/source trees.
- Use `#pragma once` and one primary type or closely related group per file.
  Include direct dependencies explicitly. Keep implementation dependencies out
  of public headers.

### Names and functions

- Use `PascalCase` for types and `camelCase` for functions, methods, parameters
  and variables. Reserve `SCREAMING_SNAKE_CASE` for constants and macros where
  appropriate. ECS components end in `Component` and systems in `System`.
- Name operations so callers can tell what they do without reading the body.
  Prefer precise domain terms over vague names such as `process`, `handle`,
  `manage`, `helper` or `data`. Avoid obscure abbreviations and redundant names.
- Keep single-use logic inline. Do not extract a helper called only once. This
  rule allows required constructors, overrides, public operations and framework
  entry points. When logic is needed twice, reuse or implement it once in the
  owning module.
- Keep signatures narrow. Avoid trivial forwarding chains, redundant wrappers
  and unnecessary templates, inheritance or callbacks. Introduce abstractions
  only to remove actual duplication or enforce a required boundary. Use
  interfaces where callers genuinely need substitution or isolation.

### Ownership and public interfaces

- Prefer values and RAII. Use `std::unique_ptr` for exclusive ownership and
  `std::shared_ptr` only for genuine shared ownership.
- Use references for required borrows. Reserve raw pointers for optional,
  non-owning access with a clear lifetime. Never adopt borrowed services or
  retain them beyond their documented lifetime.
- Give every module a minimal public interface. Make ownership, lifetime and
  behavior clear from the contract. Keep implementation types and state private.
  Avoid getters, setters and pass-through methods that merely expose internals.
- Preserve every existing comment, especially user-written comments. If a
  comment becomes inaccurate, add a clarification and keep the original.
  New comments should explain non-obvious intent, constraints, lifetime or
  execution order. Avoid restating the code.
- Follow `.clang-format`. Use a private implementation object only for concrete
  visibility or lifetime needs, with out-of-line destruction.
- Check runtime failures explicitly, including IO, resource and Vulkan failures.
  Use assertions for programmer errors and early returns for optional absence.

### Repository changes

- Do not introduce `.editorconfig` unless requested. Never fetch, sync a parent
  submodule, stage, commit or publish as an incidental cleanup action. Keep engine
  changes and application changes separately attributable.

## Build and verification

For ordinary build verification, run from the engine repository root using a
compatible existing build tree.

```sh
cmake -S . -B build_release -DCMAKE_BUILD_TYPE=Release
cmake --build build_release --parallel
```

Do not replace an existing build tree's generator/configuration. Validate engine
code/build changes through the standalone build and a real consuming application.
`./build_linux.sh` builds the existing `build_release/` tree, configuring Release
only when no cache exists. Its optional `assetc` argument selects that target;
`--clean` uses CMake's clean-first build while preserving the cache. It does not
copy retired scene applications. `run_gpu_rendering_benchmarks.sh` is a retirement
stub and must not recreate or run benchmark workloads.
Exercise affected lifecycle, input, rendering and asset paths with repeatable inputs;
inspect screenshots for visible changes. Keep genuine capability dependency
conditions (for example tools requiring physics/rendering) in CMake. Reduced builds
expose available leaf targets; the full facade still requires its complete composition.
Do not recreate the removed CTest, benchmark or source-scanning suites unless requested.

Always use **Debug** builds for profiling and performance comparisons, including
the consuming application. Never use Release timings to assess performance.
Do not change CMake compiler flags to improve performance. Keep the compiler
settings identical across runs. Verify the active configuration before measuring.
For a separate standalone Debug build, run from the engine repository root.

```sh
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug --parallel
```

For documentation-only changes validate links, public signatures, targets,
examples and command working directories, then `git diff --check`. Build/run for
changed executable inputs or unresolved concerns. Keep compile/incremental timing
comparisons meaningful when doing future performance work; no benchmark harness
is required for ordinary changes.

## Development tools and generated output

The engine builds without Python and contains no first-party Python scripts.
Do not introduce Python runtime logic, build checkers or per-model exporters.
Blender's native GLB export supplies models to the C++ importer; preserve source
assets and report unsupported capabilities explicitly. Vendor GLM's two Conan
Python recipes remain vendor-owned and are not part of this CMake build.

Keep required CMake, runtime/tool sources, JSON inputs and assets tracked. Put
reports, logs, experiments, captures and disposable checks under ignored `build*`
directories or `screenshots/`. Bytecode caches remain ignored for vendor/local
use; never blanket-ignore `.py` or `.json` source extensions. Do not recreate
retired audit scripts, test/benchmark harnesses or process-history documents.

Shader commands live in `cmake/CompileShaders.cmake`, shared by `compile_shaders`
and `shaders/compile.sh [output-directory]`. The default output is `shaders/`;
use a disposable output directory when verifying compilation. Both routes stop
on compiler failure. Shared warning options live in `GravitasCompilerWarnings.cmake`;
keep feature requirements and PUBLIC/PRIVATE target dependencies at their owners.
