# Gravitas API

Use [`gts::Uuid`](engine/core/types/Uuid.h) from `gravitas_core` for persistent identity. `Uuid::generate()` returns a new random UUIDv4 string. `Uuid::valid(text)` accepts canonical lowercase UUIDv4 with the RFC variant. Generate once during creation and persist the result.

Gravitas is a C++20 engine exposing scenes, ECS state, events and feature-specific
capabilities. Applications own their rules and content. They describe what to
present, submit typed requests and inspect supported results; the engine owns
the loop, resource realization, rendering, synchronization and platform services.

This is the public integration reference. Paths are relative to the Gravitas
repository root. In the DungeonCrawler checkout that root is `engine/`, so
`engine/core/` here means `engine/engine/core/` from the game root. Include headers
by basename through their owning CMake target, not private relative source paths.
Exact declarations are linked below. Existing `.hpp` filenames remain part of the
current API; new implementations follow the paired-header/source coding standard.

Jump to [startup](#start-an-application),
[ownership and scenes](#ownership-scenes-and-execution),
[ECS/input](#ecs-state-events-and-input),
[audio](#audio),
[transforms/rendering](#transforms-camera-and-rendering-descriptors),
[materials](#materials), [models/animation](#models-instances-and-animation),
[physics](#physics-contacts), [UI/narrative](#retained-ui-and-narrative),
[requests/results](#typed-requests-and-observed-results),
[assets/cooking](#json-assets-and-cooking), or
[tooling/captures](#tooling-diagnostics-and-captures).

## API at a glance

```mermaid
flowchart LR
    subgraph Application[Your application]
        direction TB
        Host[Startup and scene wiring]
        Rules[Rules, content and durable data]
        Views[Presentation and UI adapters]
    end
    subgraph API[Gravitas public API]
        direction TB
        Scenes[GravitasEngine / GtsScene<br/>registration, lifetime, execution]
        Core[ECSWorld / events / input<br/>time, JSON and values]
        World[Transform and physics<br/>authored pose, hierarchy, contacts]
        Dialogue[Headless dialogue<br/>graphs, choices and actions]
        Visual[Models, materials and cameras<br/>lights, meshes and particles]
        UI[Retained UI and VN<br/>widgets, resources, keybind prompts]
        Requests[Typed requests and receipts<br/>settings, screenshots, navigation]
        Tools[Tool contracts<br/>labels, observation, camera handoff]
    end
    subgraph Implementation[Engine-owned implementation]
        Private[Loop and lifecycle dispatch · resource realization<br/>GPU companions and backend · caches · tool control]
    end
    Host --> Scenes
    Host --> Requests
    Rules --> Core
    Rules --> World
    Rules --> Dialogue
    Views --> Visual
    Views --> UI
    Views --> Tools
    Views --> Requests
    Scenes --> Private
    World --> Private
    Visual --> Private
    UI --> Private
    Requests --> Private
    Tools --> Private
    Results[Application reads<br/>owned outcomes and observations]
    Requests -. owned outcomes .-> Results
    classDef app fill:#e7f0ff,stroke:#3767a3,color:#172f50
    classDef api fill:#e4f7ef,stroke:#298568,color:#163e32
    classDef internal fill:#f1edf7,stroke:#78618e,color:#362744
    class Host,Rules,Views,Results app
    class Scenes,Core,World,Dialogue,Visual,UI,Requests,Tools api
    class Private internal
```

Solid arrows show supported entry points and implementation ownership, not every
CMake dependency. The dashed arrow is an owned result returning to the caller.
Headless dialogue and core values work without a rendered UI. Presentation
adapters consume their own capabilities; ordinary rules do not manipulate UI,
GPU state, resource caches or engine command consumers.

### Choose the owning capability

| Need | CMake target | Principal headers |
| --- | --- | --- |
| Complete engine host | `gravitas_runtime`, or full `gravitas_engine` / alias `GravitasEngine` | `GravitasEngine.h`, `EngineConfig.h` |
| Scenes, ECS, events, input, JSON, time and math | `gravitas_core` | `GtsScene.h`, `ECSWorld.h`, `EcsSimulationContext.h`, `EcsControllerContext.h`, `GtsCommandBuffer.h`, `InputBindingRegistry.h`, `GtsJsonParser.h`, `GlmConfig.h` |
| Gravitas execution recipes | `gravitas_runtime_execution` | `SceneExecutionProfile.h`, `BuiltinExecutionGroups.h`, `SceneExecutionPolicy.h`, `VNExecutionProfiles.h` |
| Transform/hierarchy | `gravitas_transform` | `TransformComponent.h`, `TransformDirtyHelpers.h`, `TransformHierarchyHelpers.h`, `WorldTransformComponent.h`, `TransformSceneFeature.h` |
| Transform animation authoring/installation | `gravitas_transform_animation` | `TransformAnimationComponent.h`, `TransformAnimationMode.h`, `AnimationSceneFeature.h` |
| CPU model pose/playback and skin palettes | `gravitas_model_animation`, `gravitas_skin_palette` | `GtsAnimationPoseEvaluation.h`, `GtsAnimationPoseValidation.h`, `GtsAnimationPlayback.h`, `GtsSkinPaletteEvaluation.h` |
| Collider authoring and placement | `gravitas_physics_contracts` | `ColliderShape.h`, `ColliderJson.h`, `ColliderComponent.h`, `PhysicsBodyComponent.h` |
| Point contact with a horizontal plane | `gravitas_physics_contracts` | `GroundPlane.h` |
| Contact observations and scene shape sweeps | `gravitas_physics_contracts` | `IGtsPhysicsModule.h`, `CollisionEvent.h`, `SweepHit.h`, `ScenePhysics.h` |
| Kinematic walking | `gravitas_physics_contracts` for component values, `gravitas_physics` for simulation | `KinematicWalkerComponent.h` |
| [Directed trigger crossings](#directed-trigger-crossings) | `gravitas_physics` | `TriggerCrossing.h` |
| Closest points and penetration between two shapes | `gravitas_physics` | `ColliderContact.h` |
| Static triangle surfaces and ray queries | `gravitas_physics_contracts` for geometry, `gravitas_physics` for queries | `TriangleMesh.h`, `PhysicsRaycast.h` |
| Cloth simulation and garment controls | `gravitas_cloth` | `ClothComponent.h` |
| Collision feature installation | `gravitas_physics` | `PhysicsSceneFeature.h` |
| Collider outlines and debug profiling | `gravitas_physics` | `PhysicsDiagnostics.h` |
| Model requests, world occurrences and animation | `gravitas_model_frontend` | `GtsModels.h`, `ModelInstanceComponent.h`, `GtsModelHandle.h`, `GtsModelClipReference.h` |
| Model request/result values | `gravitas_model_contracts` | `GtsModelRequest.h`, `GtsModelRequestResult.h`, `GtsModelHandle.h`, `GtsModelClipReference.h` |
| Canonical CPU model data and validation | `gravitas_model_domain`, `gravitas_hierarchy_assets`, `gravitas_skin_assets`, `gravitas_animation_assets` | `GtsModelAsset.h`, `GtsModelValidation.h`, hierarchy/skin/animation asset and validation headers |
| CPU model import and geometry preparation | `gravitas_model_import`, `gravitas_obj_importer`, `gravitas_gltf_importer`, `gravitas_static_geometry`, `gravitas_skinned_geometry` | `IGtsModelImporter.h`, `GtsModelImportResult.h`, `GtsObjModelImporter.h`, `GtsGltfModelImporter.h`, static/skinned preparation headers |
| Model bundle serialization and cooking | `gravitas_model_serialization`, `gravitas_model_cooking` | `ModelBundleSerializer.h`, `GtsModelCooker.h` |
| CPU material authoring | `gravitas_material_frontend` | `MaterialRuntime.h`, `MaterialReferenceHelpers.h`, `MaterialReferenceComponent.h` |
| Rendering scene authoring | `gravitas_rendering` | `RendererSceneFeature.h`, camera/mesh/light/particle descriptors, `UiSystem.h`, `UiComposition.h`, `UiWidget.h` |
| Rendering frame observations | `gravitas_rendering_controller_contracts` | `RenderingControllerContext.h` |
| Window/configuration values | `gravitas_rendering_window_contracts` | `GraphicsConfig.h`, `GraphicsSettings.h`, `GraphicsMonitorInfo.h` |
| Rendering requests/results | `gravitas_rendering_command_contracts` | `RenderEngineCommands.h`, `GraphicsSettingsRequest.h`, `ScreenshotCommand.h` |
| UI font/texture acquisition | `gravitas_rendering_ui_resources` | `IUiResourceProvider.h` |
| Retained UI values and services | `gravitas_ui` | `UiEvent.h`, `UiLayout.h`, `UiTheme.h`, `UiMountTypes.h`, `UiBindingTypes.h`, `UiControllerContext.h` |
| Headless dialogue | `gravitas_dialogue` | `DialogueTypes.h`, `DialogueGraphDocument.h`, `DialogueRegistry.h`, `DialogueRuntime.h`, `DialogueSystem.h` |
| VN playback without UI | `gravitas_vn_runtime` | `VNRuntime.h`, `VNTypes.h`, `VNStage.h`, `VNCommandRegistry.h`, `VNPresentationState.h` |
| VN presentation configuration and UI extension slots | `gravitas_vn_frontend` | `VNDialogueView.h`, `VNDialogueUiConfig.h`, `VNPresentationProfile.h`, `VNFrontendStateComponent.h` |
| Complete VN integration | `gravitas_visualnovel` | `VNSystem.h`, `DialoguePresentation.h`, `DialoguePlayback.h`, frontend/playback/external-presentation/session components |
| Tool metadata/startup observations | `gravitas_tool_contracts` | `ToolEntityLabelComponent.h`, `ToolPrefabAnchorComponent.h`, `ToolSceneReloadComponent.h`, `EngineToolQueries.h`, `ToolCameraHandoff.h`, `ToolLaunchPreset.h`, `ToolSettings.h`, `MarkerToolCatalog.h`, `ToolWorkspace.h`, `DialogueToolCatalog.h` |
| CPU asset manifests | `gravitas_asset_manifest` | `AssetManifest.h`, `AssetManifestPaths.h` |
| Prepared visual assets | `gravitas_visual_assets` | `VisualAsset.h` |
| Authored scenes and prefabs | `gravitas_composition` | `SceneComposition.h` |
| Read-only frame telemetry | `gravitas_profiling` | `GtsFrameStats.h`, `ISceneFrameStats.h` |
| Diagnostic drawing | `gravitas_debugdraw` | `DebugDrawPrimitives.h`, `DebugDrawSceneFeature.h` |
| Collider visualization | `gravitas_diagnostics_physics` | `PhysicsDebugSceneFeature.h` |
| Shared asset values / offline cooking | `gravitas_asset_contracts`, `gravitas_cooked_assets`, `gravitas_asset_cooking`, executable `assetc` | `GtsStaticVertex.h`, `AssetTypes.h`, `AssetSerializers.h`, `TextureCooker.h`; cooker CLI below |

`gravitas_model_frontend` composes lower model targets, including world creation,
instances and public request/result contracts; prefer it for application model integration.
Link the narrow target when only values, authoring or observations are needed.
Do not obtain a missing header by exporting a source parent or linking an entire
runtime/tools implementation. Application code consumes the owning public
declarations; engine implementation headers are not an application API. CMake
PUBLIC/PRIVATE dependencies define normal include/link visibility. There is no
per-file JSON permission catalog or source scanner; review remains necessary for
deliberate relative/absolute include bypasses.

## Start an application

The [runtime facade](engine/runtime/GravitasEngine.h) owns its implementation and
is noncopyable. `EngineConfig` owns graphics, simulation, audio and tool startup values.
Its defaults select the normal engine composition. The complete facade currently
requires rendering, Vulkan, tools, debug draw and physics targets. Disabling one
omits the full facade; use available leaf capabilities for a reduced/CPU-only
program. Hiding tools at runtime does not remove their build dependency.

The engine preserves a host's generator and multi-config configuration list.
`./build_linux.sh [--clean] [assetc]` configures Release only for a new
`build_release/` tree; otherwise it builds that tree's existing configuration.
`--clean` cleans build products before rebuilding without deleting the cache.
The script builds engine targets in place; retired sample executables are not
copied to the source root. The legacy GPU benchmark runner reports retirement
and exits unsuccessfully without creating output or running workloads.

`compile_shaders` and `shaders/compile.sh [output-directory]` share the
shader commands in `cmake/CompileShaders.cmake`. The shell entry point works from
any working directory. Both use `glslc`, default to output under `shaders/`, and
stop on the first compiler failure. Supply a disposable directory to the shell
entry point when checking compilation without replacing shipped binaries.
Outputs mirror the stage directories under `shaders/`. The scene and shadow
variants of `scene/skinned.vert` share one source. Shared includes live in `shared/`.

Platform ownership, raw-input event wiring and the fixed-step accumulator are
private paired implementations under `engine/runtime/platform/` and `loop/`.
The facade's private owner separates scene/module lifecycle from frame execution;
applications do not include those implementation headers. Platform input objects
and the scene manager have value ownership, graphics retain exclusive ownership,
and the frame timer lives for the duration of `start()`. Simulation tick rates
must be positive; invalid rates throw `std::invalid_argument` during construction.

For an external CMake host, adjust the engine source path:

```cmake
cmake_minimum_required(VERSION 3.20)
project(ExampleApplication LANGUAGES CXX)
add_subdirectory(path/to/Gravitas gravitas)
if(NOT TARGET GravitasEngine)
    message(FATAL_ERROR "This application needs the complete Gravitas runtime")
endif()
add_executable(example main.cpp ExampleScene.cpp ExampleScene.h)
target_compile_features(example PRIVATE cxx_std_20)
target_link_libraries(example PRIVATE GravitasEngine)
```

The following paired scene is a minimal camera-only host. It deliberately renders
an empty world; add application entities/resources afterward. The methods are
required scene interface overrides. Scene installers and descriptors need their
own headers; the facade does not implicitly publish their implementations.

`ExampleScene.h`:

```cpp
#pragma once
#include "GtsScene.h"

class ExampleScene final : public GtsScene
{
public:
    void onLoad(EcsControllerContext& ctx, const GtsSceneTransitionData* data) override;
    void onUpdateSimulation(const EcsSimulationContext& ctx) override;
    void onUpdateControllers(const EcsControllerContext& ctx) override;
};
```

`ExampleScene.cpp`:

```cpp
#include "ExampleScene.h"
#include "CameraDescriptionComponent.h"
#include "RendererSceneFeature.h"
#include "SceneExecutionPolicy.h"
#include "TransformComponent.h"

void ExampleScene::onLoad(EcsControllerContext& ctx, const GtsSceneTransitionData*)
{
    resetSceneWorld();
    gts::rendering::installRendererFeature(*this, ctx, gts::execution::rendererExecutionInputs());
    const Entity cameraEntity = ecsWorld.createEntity();
    TransformComponent pose;
    pose.position = {0.0f, 1.0f, 4.0f};
    CameraDescriptionComponent camera;
    camera.active = true;
    camera.target = {0.0f, 0.0f, 0.0f};
    camera.matchViewportAspect = true;
    ecsWorld.addComponent(cameraEntity, pose);
    ecsWorld.addComponent(cameraEntity, camera);
}

void ExampleScene::onUpdateSimulation(const EcsSimulationContext& ctx)
{
    ecsWorld.updateSimulation(ctx);
}

void ExampleScene::onUpdateControllers(const EcsControllerContext& ctx)
{
    ecsWorld.updateControllers(ctx);
}
```

`main.cpp`:

```cpp
#include "ExampleScene.h"
#include "GravitasEngine.h"
#include <memory>

int main()
{
    GravitasEngine engine;
    engine.registerScene("main", [] { return std::make_unique<ExampleScene>(); });
    if (!engine.setActiveScene("main"))
        return 1;
    engine.start();
}
```

`registerScene` retains a factory returning exclusive scene ownership, plus
optional `RegisteredSceneInfo`. Re-registering an ID replaces that entry.
`setActiveScene` is synchronous host integration; check its boolean result.
`start()` runs the loop and coordinated shutdown and requires a loaded scene.
Construction, factory, load and platform/resource failures can throw; choose the
host's top-level error reporting. Destruction also unloads a scene if `start()`
never ran or unwound. This is not a scene-load rollback facility.

Configure project paths before using application persistence. `GtsPaths` exposes
process-wide project-root configuration, not a universal asset search guarantee.
The host owns resource copying/cooking and its working directory. For
DungeonCrawler, launch from its `build/src/`, where copied resources exist.

## Ownership, scenes and execution

| Object | Owner / valid use |
| --- | --- |
| Engine instance | Host; factories and captured session objects must remain valid while used |
| Active scene and `ECSWorld` | Runtime/scene; replacement destroys the old scene |
| `Entity`, UI handle, material handle | Identity in its originating live world/document/runtime; never a save-file or cross-scene identity |
| Frame context and module/service pointers | Non-owning borrow for the current call; do not cache, delete or adopt into smart owners |
| Scene resource reference | Scene-owned; valid until scene reset/destruction |
| Event argument / component view | Immediate callback/query borrow; copy needed values before returning or invalidating storage |
| Model handle | Shared immutable resource; retains content, not a world or runtime service |
| Model clip reference | Non-owning identity within its retained model resource |
| Graphics receipt | Owned shared const observation; may outlive frames/scenes, read on engine thread |
| Durable game/session snapshot | Application-owned plain values; no outgoing-world IDs, services, UI state or GPU bindings |

[GtsScene](engine/core/scene/manager/GtsScene.h) exposes `onLoad`, fixed-step
`onUpdateSimulation`, per-frame `onUpdateControllers` and `onUnload`. Its protected
world and `resetSceneWorld()` support scene implementation. Reset clears systems,
entities/subscriptions, registered world state, scene resources and feature
installation bookkeeping. Clearing only the world does not release scene resources.

`createSceneResource<T>(args...)` creates one exact unqualified object type;
duplicate creation throws before constructing another. `findSceneResource<T>()`
returns a borrowed pointer or null, without creating anything.
`requireSceneResource<T>()` returns a borrow or throws `std::logic_error`.
These are generic ownership operations; feature access belongs to its feature API.

On a switch the runtime validates the destination, synchronizes graphics,
runs module unload hooks, clears retained UI borrowers, unloads/resets/destroys
the old scene, then constructs and loads the destination through its module hooks.
UI is cleared once before `onUnload`. Release scene state there and mount
new compositions during the next load.
Unknown IDs leave the old scene intact. A registered factory/load exception can
occur after teardown and propagates; there is no general rollback. Direct
destruction of an isolated scene does not invoke its virtual `onUnload`.
It still clears the world before releasing scene resources, so systems and
components cannot outlive the scene resources they borrow.

Simulation systems derive from `ECSSimulationSystem` and receive
`EcsSimulationContext { world, dt, input }`; controllers derive from
`ECSControllerSystem` and receive a frame context. The world owns systems added
with `addSimulationSystem<T>(group, args...)` or `addControllerSystem<T>(group, args...)`.
Registration order matters. Explicit groups/selections determine participation;
use `SceneExecutionProfile`/`BuiltinExecutionGroups` when composing Gravitas.
Modules accept supplied selections/groups and do not import those runtime recipes.
Execution-profile operations and VN/rendering recipes are compiled by
`gravitas_runtime_execution`; group masks remain compile-time header values. Link
that target when using the recipes on their own. Its public declarations remain
available in reduced capability builds.

Authoritative mechanics use fixed simulation `dt`; UI, animation presentation,
debug cameras and tools use their established controller timing. Pause can stop
simulation while controllers continue. VN overlay/fullscreen policies select
groups explicitly. Preserve writer/resolver/consumer order and existing command
flush boundaries; fixed timestep alone does not promise cross-engine/platform
determinism. Queued ECS structural commands flush after the current system.

The runtime polls raw input and derives actions before advancing fixed ticks.
It prepares the workspace and resolves the viewport before UI input dispatch.
Each completed simulation tick consumes its latched edges. The runtime applies
editor commands before scene controllers and refreshes the viewport on a
workspace change. In World the tool shell and camera run before scene controllers.
Gizmos, picking and debug drawing run after the scene has published its view.
After controllers finish, rendering extensions and scheduled screenshot requests
run before rendering. Pause/scene/quit commands run afterward; capture exit is
honored after that render. Coordinated shutdown synchronizes graphics, unloads
scene/UI borrowers, unregisters modules in reverse order and then shuts down
graphics. Repeated shutdown is harmless.

## ECS state, events and input

Core also provides these foundational utilities through `gravitas_core`:

| Header | Contract |
| --- | --- |
| [GtsPaths.h](engine/core/paths/GtsPaths.h) | `setProjectRoot(path)` stores a lexically normalized application root; `getProjectRoot()` borrows it, falling back to the compiled engine root before it is set. Set it at startup; changing it is not synchronized. |
| [DirectoryListing.h](engine/core/paths/DirectoryListing.h) | `gts::DirectoryListing listing{".json"}` filters regular files by exact extension. `listing.refresh({root})` returns true when it rescans recursively after roots or directory timestamps change. `listing.files()` borrows the stored paths until the next scan or destruction. Check file contents separately for in-place edits. |
| [EnginePaths.h](engine/core/paths/EnginePaths.h) | Read-only compiled engine/resource paths; `ENGINE_ROOT_CSTR` and `ENGINE_RESOURCES_CSTR` are constant pointers. |
| [Timer.h](engine/core/time/Timer.h) | `tick()` advances elapsed seconds/frame count and returns frame delta seconds; `getElapsedTime()` and `getFrameCount()` observe that timer. Replaces `Timer.hpp`. |
| [JobSystem.h](engine/core/threading/JobSystem.h) | `gts::JobSystem jobs(workerCount)` owns a fixed number of helper threads. `jobs.workerCount()` excludes the caller. See [parallel jobs](#parallel-jobs). |
| [EnumName.h](engine/core/types/EnumName.h) | `gts::enumValue` and `gts::enumName` search an array of `gts::EnumName<Enum>` and return the first match or `std::nullopt`. Names borrow the underlying strings. |
| [Tween.h](engine/core/tween/Tween.h) | `gts::tween::Tween<T>` owns interpolation state; `lerp` and `applyEase` provide shared interpolation/easing. Template definitions remain in the header; easing links through core. |
| [MotionPath.h](engine/core/tween/MotionPath.h) | `gts::tween::MotionPath` owns a 3D path. `length()` gives its approximate length in world units. `sample(progress)` returns a position and a unit direction in point order. |
| [EngineServiceRegistry.h](engine/core/module/EngineServiceRegistry.h) | Registration borrows a service by type; lookup returns an optional non-owning pointer. Unregister/clear remove borrows without deleting services. |
| [IEngineModule.h](engine/core/module/IEngineModule.h) | Engine composition supplies lifecycle, input-registration and service-registration hooks. Default hooks do nothing; implementations link through core. |

Construct a path from a span of `MotionPath::Point` values. Each point selects
the interpolation to the next point. Linear segments are straight. Smooth
segments use cubic Hermite interpolation with automatic tangents. The path
precomputes distances at construction and borrows no point storage. Sampling
is stateless, performs no allocation on success and clamps finite progress to
the range [0, 1]. Progress measures a fraction of total distance, approximated
with 64 subdivisions per smooth segment. At a corner the outgoing direction
wins. At a zero derivative the segment chord supplies the direction.

```cpp
using Path = gts::tween::MotionPath;
const Path::Point points[] = {
    {{0, 0, 0}, Path::Interpolation::Linear},
    {{1, 0, 0}},
    {{3, 1, 0}},
    {{4, 1, 0}, Path::Interpolation::Linear},
    {{5, 1, 0}}
};
const Path path(points);
const float distanceFraction = gts::tween::applyEase(gts::tween::TweenEase::SmoothStep, progress);
const auto pose = path.sample(reverse ? 1.0 - distanceFraction : distanceFraction);
const auto forward = reverse ? -pose.direction : pose.direction;
```

The caller supplies `progress` and `reverse` and owns playback timing. Include
`Tween.h` for easing. Construction requires at least two finite points, distinct
consecutive positions, valid segment modes and resolvable distance increments.
Invalid inputs, including nonfinite progress, throw `std::invalid_argument`.
Sampling a position outside the float range throws `std::overflow_error`.

### Parallel jobs

The full runtime owns its job system across scene changes and renderer
rebuilds. It reserves one logical CPU for the participating caller, using
the startup affinity mask on Linux and Windows when available. Elsewhere
it uses the hardware concurrency hint. Unknown or single-CPU capacity
selects inline execution.

Use `jobs.parallelFor(count, task, maxWorkers)` for independent indices.
The last argument is optional and limits helpers for that call. The caller
participates. With zero helpers or a single index the work runs inline.
An empty range does nothing.

```cpp
gts::JobSystem jobs(2);
std::vector<unsigned> squares(16);
jobs.parallelFor(16, [&](unsigned i) { squares[i] = i * i; });
```

Each index from zero through `count - 1` runs once in unspecified order.
The callable is borrowed through completion and may be temporary, named,
const or move-only. It must support concurrent calls on disjoint outputs.
A nested range on the same instance runs inline on the invoking thread.
Overlapping top-level calls on one instance throw `std::logic_error`.
Keep the system alive until all calls finish. Avoid cross-system waits.

After all indices finish, the submitting thread sees the results and
rethrows the original exception from the lowest failing index, if any.
Completed writes remain in place. The system can be reused after failure.

In a composed frame, `ctx.frameData.get<gts::JobSystem*>()` provides the
runtime job system to controllers. Borrow it only for the current call.
An independent host may provide the same typed slot or leave it empty.
Particle simulation uses the same indexed work in serial when absent.
Workers update independent emitters. Resource binding, budget reduction
and publication in traversal order stay on the controller thread.

### World operations

[ECSWorld](engine/core/ecs/world/ECSWorld.h) creates/destroys entities, stores
components/singletons, registers systems and dispatches typed events. Add/check
components with `addComponent`, `hasComponent` and `getComponent`. Adding a component
the entity already owns replaces its value in place and invokes the add callback
once without invoking the removal callback. Structural changes can invalidate
component references. Reacquire them after mutations. Use `world.commands()`
for deferred structural edits when iterating. `forEachNonstructural` rejects
immediate structural mutation. Its row references must not escape the call.

Use `world.createEntityWith(transform, mesh, material, bounds)` to copy initial
components directly into one row. Each type must be distinct. Duplicate types
throw `std::invalid_argument`. Add callbacks run in argument order after the
complete row is available. If a callback removes a later component, its add
callback is skipped. Use individual `addComponent` calls when callbacks need
to observe intermediate states.

`world.commands().insertComponents(entity, a, b)` copies its arguments into
one deferred command. At flush, the entity must exist and each supplied type
must be distinct and absent. Violations throw `std::invalid_argument` before
changing the row. The same callback order applies after insertion.

Core ECS, scene, context, system and event headers use `.h` names and link through
`gravitas_core`; ordinary implementations live in paired `.cpp` files and template
definitions remain in headers. `Entity::id` uses the 32-bit `EntityId` alias.
Archetype columns and component-operation registries are storage implementation,
not an application integration API.

`getLastControllerTimingSamples()` observes the last frame's samples. Hosts combining
external and registered controllers call `world.beginControllerFrame(ctx)` once
with that world's frame context before either runs, including frames that skip
scene updates. This resets samples and per-name indices. Standalone
`updateControllers(ctx)` starts a fresh collection on each call with an unmarked
context. Host-owned controllers contribute through `recordExternalControllerTimingSample`. Individual
profile accumulation and internal sample recording remain private.

`publish(event)` calls subscribers synchronously before returning on the engine
thread. `subscribe<Event>(handler)` returns a `SubscriptionToken`; keep that token
for as long as the handler should be active. Destroying it unsubscribes. Handlers
may copy semantic values into later work, but must not retain the event argument
or synchronously destroy their own scene. World reset releases scene subscriptions.
The platform event bus is separate infrastructure, not the application domain bus.
[GtsPlatformEventBus](engine/core/event/GtsPlatformEventBus.h) owns queued events
until `dispatch()` delivers a detached batch; events emitted by handlers wait for a
later dispatch. It has a stable identity and cannot be copied or moved.
[SubscriptionToken](engine/core/event/SubscriptionToken.h) remains move-only and
releases its subscription on destruction; tokens may safely outlive their bus/world.

[InputBindingRegistry](engine/core/input/binding/InputBindingRegistry.h) maps
named actions to `InputTrigger`, activation mode, context and pause policy.
Startup registers defaults; settings code persists/rebinds only actions it owns.
`bindDefaults` preserves actions that already have bindings, but does not retain
an explicitly unbound action as a separate default override.

| Operation | Intended caller / timing |
| --- | --- |
| `bind`, `bindDefaults`, `unbind`, `unbindAll`, `rebind` | Startup/settings integration; do not erase another owner's actions |
| `pushContext`, `popContext`, `clearContextStack` | Explicit modal/context owner; balance entry and exit |
| `isHeld`, `axisValue` | Action state consumers |
| `requestRelativeMouse()` | Frame controllers request captured motion for the next poll and read this frame's relative mouse displacement |
| `relativeMouseRequested()` | Platform integration checks the request before polling |
| `modifierFlagForKey(key)` | Map either side of a modifier key to its shared flag, or return `ModifierFlags::None` |
| `isPressed`, `isReleased` | Frame controllers; current frame edges |
| `isSimulationPressed`, `isSimulationReleased` | Fixed simulation; edges latched across frames without ticks and consumed once |
| `update(InputSnapshot, relativeMotion = {}, keyboardActions = {})`, simulation-edge completion | Runtime/input integration, not mechanics |
| `getRoutingConflicts`, trigger/binding queries | Read-only diagnostics/settings |

For a routed `Held` mouse binding, a complete click between polls can
make both `isPressed` and `isReleased` true in one frame while `isHeld`
stays false. This does not queue fixed-step edges for held bindings.

Call `requestRelativeMouse()` each frame while the controller owns the pointer.
The returned `glm::dvec2` is the change in virtual window coordinates since the
start of polling (right and down positive). It is zero on initial acquisition.
Apply sensitivity directly without multiplying by frame time. Multiple reads
in a frame return the same displacement. The platform consumes the request via
`IGtsGraphicsModule::pollWindowEvents(bool relativeMouse)` and passes the result
to the registry update, which clears the request. The GLFW window disables the
cursor during capture and keeps virtual motion out of absolute UI coordinates.
Focus loss or a poll without a request restores normal cursor mode.

Use `allowModifiersWhileHeld(action, heldAction)` to allow extra modifiers
only while an exact Held binding for the second action routes in the same
context. Explicit chords in the context or global bindings take precedence.
The rule adds no triggers and is outside serialized bindings. Unbinding all
triggers for the receiving action, clearing or replacing bindings removes it.

Contexts route newest-first, then global. Passthrough bindings observe without
reserving input. Exclusive bindings reserve against lower contexts; distinct
exclusive sibling actions claiming the same input are suppressed and reported.
Paused gameplay bindings neither evaluate nor reserve input. The registry does
not replace UI pointer capture/modal routing or application input-block reasons.
Engine commands run before UI dispatch; application controllers must publish
semantic gating at the right frame boundary. `IInputSource` is the platform/test
sampling boundary, not something stored in gameplay snapshots.

A nonempty `keyboardActions` span restricts keyboard routing to the listed
action names for that poll. Other keyboard bindings cannot reserve keys,
queue simulation edges or trigger rebinding. A held key stays captured
through release. A fresh press uses the current routing policy. The default
empty span permits ordinary routing. Mouse bindings and the ordered raw
keyboard stream remain available during capture.

Raw-input contracts use [IInputSource.h](engine/core/input/source/IInputSource.h),
[InputManager.h](engine/core/input/raw/InputManager.h),
[InputWriter.h](engine/core/input/raw/InputWriter.h),
[InputSnapshot.h](engine/core/input/snapshot/InputSnapshot.h) and
[GtsKeyTranslator.h](engine/core/input/raw/GtsKeyTranslator.h), linked through
`gravitas_core`. `InputWriter` borrows its manager; snapshots borrow their input
source for the current frame and do not copy device state. Raw press/release flags
latch every transition until `beginFrame()` clears them, so a press and release
within one frame can both be observed. The action registry separately retains
simulation edges until a fixed tick consumes them.

`InputWriter::onTextInput(char32_t)` records committed characters.
`IInputSource::keyboardEvents()`, `InputSnapshot::keyboardEvents()` and
`InputBindingRegistry::keyboardEvents()` expose a frame-local span of
`GtsKeyEvent` in delivery order. A nonzero `textCodepoint` denotes a
character. Other records describe a physical key press, repeat or release.
Repeated presses remain in the stream without adding extra action edges.
Custom input sources without an event stream return an empty span.

`InputBinding.h` owns binding/trigger values, modifier operators and
`hasModifier(value, flag)`. Input values, raw sampling and routing have paired
implementations; applications continue to own defaults and persistence policy.
`InputBindingSerializer.h` parses/serializes binding documents and provides generic
file helpers. A failed load preserves its output document; save reports stream
write/close failures. The application selects and checks its document version.
After loading JSON and checking the version, use `readInputBindingDocument(root)`
to decode the same value. Invalid field types throw `std::invalid_argument`
and unrecognized trigger or policy values return an empty optional.

[InputBindingDisplay.h](engine/core/input/binding/InputBindingDisplay.h) exposes
`formatInputTrigger(const InputTrigger&)`, returning an owned display string such
as `F`, `CTRL+F` or `MOUSE 1`. It shares keyboard names with `InputKeyNames.h` and
formats modifiers in Ctrl, Shift, Alt, Super order. It does not query bindings,
choose an action, load defaults or persist settings. Formatting a gamepad trigger
does not imply input support: the current registry evaluates keyboard and mouse
buttons only. The registry captures mouse buttons from zero up to, but excluding,
`InputBindingRegistry::MaxMouseButtons`.

## Audio

Link `gravitas_audio` alone or use `GravitasEngine`. Include
[Audio.h](engine/modules/audio/api/Audio.h). Use one control thread for all
operations, handle destruction and observations. Each audio instance owns its
output and resources. No graphics, world or window is needed for offline use.

```cpp
gts::audio::Audio audio;
std::string error;
const auto clip = audio.loadClip(path, error);
if (!clip)
    throw std::runtime_error(error);
const auto voice = audio.play(clip, {.loop = true, .gain = 0.5f}, error);
if (!voice)
    throw std::runtime_error(error);
std::array<float, 960> stereo{};
if (!audio.renderOffline(stereo, error))
    throw std::runtime_error(error);
audio.stop(voice);
```

`loadClip` decodes a mono or stereo file at load time. Use PCM WAV for
portable fixtures. Each `play` retains the samples with an independent cursor.
Both operations return an empty handle and fill the error string on rejection.
A voice belongs to its originating instance. Dropping its handle permits
playback to continue. `voice->state` distinguishes pending, playing, finished,
stopped and failed playback. Inspect `voice->error` on failure. Terminal results
survive voice retirement. Stopping an inactive or foreign voice returns false.

`renderOffline` mixes interleaved stereo floats at 48 kHz, rejects partial
frames and calls `update()` to start pending voices and collect completions.
A finished voice has reached the end of its source in the mix.

For a composed application set `config.audio.output` before constructing
`GravitasEngine`. The default `gts::audio::Output::Disabled` creates no
audio runtime, device or workers. Choose `Device` for live playback or
`Offline` for silent advancement using unscaled frame time. A standalone
`Audio` defaults to offline. For standalone live playback construct
`Audio({Output::Device})` and call `update()` once per frame. Check
`outputStatus().error` on startup and during playback. A failed device
does not silently switch to offline. The status includes the backend name.
If a live device stops or its mix clock stalls for a full second between
updates, active voices fail. Recreate the runtime to reopen the device.

In scene load and controllers include
[AudioControllerContext.h](engine/modules/audio/api/AudioControllerContext.h)
and `Audio.h`. Borrow `gts::audio::controllerContext(ctx).audio` only for
that call. It is null when disabled. The runtime advances audio after
controllers, including frames without a simulation tick. Leave `update`
and `renderOffline` to the host. Register presentation controllers in
`gts::execution::groups::Audio`.

Use `setListener({eye, forward, up})` after resolving the view. Provide
finite positions in metres and nonparallel directions in right-handed
Y-up, −Z-forward space. Add `.source = gts::audio::PointSource{position,
1.0f, 8.0f}` to play options for a mono point source. It waits for the
first listener, then attenuates linearly from the positive inner distance
to silence at the larger outer distance. Call `setPosition(voice, position)`
to move it. Invalid poses and edits to non-spatial voices return false.
Omit the source for non-spatial playback.

### Voice controls and ownership

`PlayOptions` defaults to a single scene play on `Bus::Effects`, unity gain
and priority zero. Set `loop` for repeated playback. Choose Effects, Voice,
Ambience or Music under Master. `setGain(voice, gain, seconds)` and
`setBusGain(bus, gain, seconds)` accept finite nonnegative linear gain.
Durations default to zero. Positive ramps take 1 to 4,294,967,295 mix frames.
`stop(voice, seconds)` fades a playing voice before stopping. Pending and
paused voices stop immediately. An explicit stop fade runs to completion
on the mix clock. Edits return false for invalid values or unavailable
targets. `setBusPaused(bus, paused)` freezes and resumes playback cursors
at update. Muting with zero gain keeps time running.

`AudioConfig::maxVoices` defaults to 64 and must be positive. Pending and
paused voices count. At capacity, only a strictly higher integer priority
can replace the oldest voice at the lowest priority. Its handle reports
`PlaybackState::Preempted`. Other requests fail without disturbing playback.

Engine pause and editor suspension pause scene voices independently of
bus pause. The pause menu and VN execution profiles include the Audio
group and can apply their own bus policy. Scene reset or unload stops
scene voices and clears the listener. `Lifetime::Engine` allows non-spatial
playback to continue across scenes. Unsubmitted starts are discarded on
reset. Keep handles in memory only. There is no service during scene unload.
Shutdown stops outstanding voices and invalidates clip handles.

### Streams and music transitions

`openStream(path, error)` validates a nonempty local track with a known
length and returns a clip handle. Keep the file available while playing.
Each `play` opens an independent cursor on the audio
resource worker. Loops up to one second long decode into memory to avoid
refill gaps. Longer tracks use paged streaming. A request can still fail
after validation. Observe the returned voice on the control thread.
A pending voice can be stopped before it starts. Keep updating while
streams prepare. Closing a stream can wait for an outstanding file read
on the control thread.

```cpp
const auto track = audio.openStream(path, error);
if (!track)
    throw std::runtime_error(error);
const auto music = audio.play(track, {.bus = gts::audio::Bus::Music,
                                      .lifetime = gts::audio::Lifetime::Engine,
                                      .loop = true}, error);
if (!music)
    throw std::runtime_error(error);
```

Once a non-spatial voice is playing, `audio.crossfade(music, next, 1.5f, error)`
returns a new voice for the prepared clip or stream handle `next`. It inherits
the previous play options, including the target gain. Reserve a spare voice
and specify a positive duration. Preparation can take several frames.
The old track begins fading out only once the incoming track starts.
Stopping the pending replacement or a preparation failure leaves the old
track playing. Keep both handles to observe their independent results.

## Transforms, camera and rendering descriptors

Author [TransformComponent](engine/modules/transform/components/TransformComponent.h)
local position/rotation/scale. Use `gts::transform::setLocalPosition(world, entity, position)`
from `TransformDirtyHelpers.h` to write an existing transform and invalidate
it once, even for the same position. After direct or batched edits call
`gts::transform::markDirty(world, entity)` once.
`WorldTransformComponent` is resolved/published state for readers. Hierarchy
attachment/detachment uses `TransformHierarchyHelpers.h`, including explicit
preserve-local/preserve-world behavior; do not maintain a second hierarchy resolver.

Transform values and helpers link through `gravitas_transform`; ordinary matrix,
dirty-marking and hierarchy implementations live in paired `.cpp` files.
`resolvedWorldMatrix(const ECSWorld&, Entity)` reads the current authored hierarchy
without publishing or mutating world state. Reparenting defaults to `PreserveLocal`;
`attachToParentPreserveWorld` requests local-pose decomposition against the new
parent. A decomposition failure leaves the local pose unchanged; attachment itself
is not rolled back. `decomposeMatrixToTransform` returns false without changing
its output when decomposition fails. The returned Euler angles follow the
same X, Y, Z multiplication order as `TransformComponent::getModelMatrix()`.

### Named attachments and lifetime

With the transform runtime installed, use `TransformHierarchyHelpers.h` from
`gravitas_transform` for parts that should live and die with a parent.
Both entities need a `TransformComponent`. Author the child's pose in local
coordinates. A named part can itself be the attachment point for more parts.

```cpp
TransformComponent socket;
socket.position.y = 0.7f;
const Entity part = world.createEntityWith(socket);
gts::transform::attachOwnedChild(world, part, root, "flame");
const Entity flame = gts::transform::findAttachment(world, root, "flame");
```

Names are case-sensitive and unique among direct attachments of one parent.
Lookup returns `INVALID_ENTITY` on a miss. Repeating the same link is harmless.
Giving the same child a new name under its current parent preserves sibling order.
An empty name, missing transform, duplicate name on another child or cycle
throws `std::invalid_argument` before changing the previous link.

To enumerate a marker group, read the parent's
[`HierarchyComponent`](engine/modules/transform/hierarchy/HierarchyComponent.h)
and visit its `children` in order. A child's nonempty `ownedAttachmentName`
identifies a named attachment. Treat both fields as read-only and use
the hierarchy operations for all edits. Reacquire the list after structural
changes, including an editor reload.

Destroying a parent or removing its hierarchy destroys its owned descendants
synchronously. Ordinary children become roots. Destroying a part removes its
name. `detachFromParent` or ordinary reparenting releases ownership and the
name. Attaching an existing part to a new owner transfers it with its local
pose intact. Track only the roots for cleanup. `countOwnedEntities(world, roots)`
counts a span of distinct live roots and their owned descendants, excluding
ordinary children. Supply each tree once.

### Transform installation and resolution

`installTransformRuntime` installs lifetime and component callbacks without
scheduling a controller. `installTransformResolver` appends resolution at the
caller's chosen registration position. `installTransformFeature` combines both.
Install writers before the resolver and consumers afterward. Physics also resolves
before contacts. Scene overloads guard feature installation; low-level world
installers are explicit operations and do not reorder/deduplicate systems for you.

For explicit CPU resolution, `TransformWorldResolver.h` exposes `resolve(world)`;
the controller wrapper is `TransformSystem.h`. Resolution expands dirty roots to
their descendants, processes parents before children, then publishes resolved
components and versions. Dirty queues and publication bookkeeping are private
world-owned state and are released automatically on clear/destruction.
`TransformInvalidationLifecycle.h` exposes capability-level publication callbacks
through `registerWorldTransformPublishedCallback`. Duplicate registration is ignored;
callbacks run after each resolved component is published and last until world
clear/destruction. They must not retain borrowed components, clear the world or
change callback registration during notification.

### Rendering scene authoring

Rendering installs through
[installRendererFeature](engine/modules/rendering/scene/RendererSceneFeature.h).
It owns the concrete registration order, scene/world resource borrowing,
descriptor companions and teardown. The runtime supplies a resource provider
that outlives the world. Installation in an isolated world without a provider
skips camera buffer allocation and leaves the active-camera view invalid.
Public authoring does not entail explicit renderer cache resets.

| Authoring surface | What the application supplies |
| --- | --- |
| `CameraDescriptionComponent` + `TransformComponent` | Active camera, eye pose, target/up, FOV, aspect and near/far planes |
| `CameraControlOverrideComponent` | Application-owned camera input, retaining the normal matrix pipeline |
| `StaticMeshComponent`, `QuadMeshComponent`, `DynamicMeshComponent` | Direct/procedural geometry intent; call `gts::rendering::markDynamicMeshChanged(world, entity)` after editing dynamic vertices/indices/attributes |
| `MaterialReferenceComponent` | World-scoped CPU material identity |
| `DirectionalLightComponent`, `PointLightComponent`, `SpotLightComponent`, `EnvironmentLightComponent` | Light color, strength and source-specific settings |
| `SceneLightingComponent` | Optional world singleton for ambient colors, fog, bloom and exposure |
| `ParticleEmitterComponent`, `TextureAnimationComponent` | Effect/animation authoring values; simulation/extraction remains engine-owned |
| `RenderableRuntimeStatus`, `ActiveCameraViewStateComponent` | Read-only readiness/projection observations, never authoring state |

Include `StaticMeshComponent.h` and call `gts::rendering::preloadStaticMesh(ctx, mesh)`
from a controller to warm the static geometry cache without creating an entity
or allocating an object slot. With `useMeshMaterials`, this also resolves cooked
submesh materials for the current world and returns their handles in draw order.
With `useMeshMaterials`, set `unlit = true` to skip lighting while retaining
the base color texture. `StaticMeshComponent::tint` defaults to white and
multiplies the base color at draw time. Preloading returns shared material
handles independent of the object tint.
The vector is empty without a provider or mesh materials. Entity-level material overrides remain
separate. The call uses the ordinary binding path and can block on first use.
Spread requests across frames when preparing future views. Without a resource
provider the call does nothing. Ordinary binding works without preloading.

Rendering computes view/projection matrices and Y inversion, owns GPU camera
companions/buffers and uploads after the appropriate frame fence. Do not allocate
camera/object slots, write GPU components or manually reproduce that pipeline.
Editing camera active/target/lens values requires no private GPU dirty flag.
Use the observed active-camera view for UI projection, not as a mutable camera.
Tools author the camera pose and lens before scene controllers. Let the
renderer install transform resolution when using its default camera controls.
It registers those controls first so movement affects the current frame.
Register application pose writers before transform resolution. Rendering
resolves transforms, updates camera matrices and publishes the selected view
in the scene camera pass. Register camera-dependent UI after the renderer
feature so it sees the same view as gizmos, picking and drawing. The renderer
takes the eye position and matrices from the same pose.
With `CameraDescriptionComponent::matchViewportAspect`
enabled, the camera system keeps `aspectRatio` synchronized with the displayed
scene viewport before calculating the projection. The default is `false` for
cameras with an application-authored aspect ratio. The runtime reads the current
window size before preparing the viewport for every scene load, including
the initial `onLoad` before the frame loop starts.

[`ActiveCameraViewStateComponent::projectToViewport`](engine/modules/rendering/ecssetup/camera/components/ActiveCameraViewStateComponent.h)
takes a world-space `glm::vec3` and returns `std::optional<glm::vec2>`. An invalid
view, a point behind the camera or a point outside the clip volume returns
`std::nullopt`. Visible points use the same normalized coordinates as picking,
from (0, 0) at the top left to (1, 1) at the bottom right of the scene viewport.
The default `ViewportClip::Frustum` checks all clip planes. For a line whose
ends may lie outside the viewport, pass `ViewportClip::DepthOnly` to retain
offscreen X and Y coordinates for clipping by the UI. Both modes reject points
outside the depth range. The projection matrix already accounts for Y inversion.
Use the projected position directly on a full-size canvas on the default UI surface.

Camera controls, matrix/binding/lifecycle systems, extraction/culling pipelines and
light extraction are compiled renderer implementations. Their include directories
are private to engine integration, as are camera/object/mesh GPU companions,
texture-animation/world-text runtime components and scene-feature subinstallers.
Applications use `RendererSceneFeature.h`, the authored components above, bounds/
culling flags and read-only observations. Engine consumers use the paired `.h`
system/extraction headers in place of the former `.hpp` files. Camera default
bindings are compiled and retain their existing actions and pause policy.

`markDynamicMeshChanged`, declared in `DynamicMeshComponent.h`, increments the
geometry version (wrapping the maximum to 1) and queues geometry synchronization.
Unchanged versions and already failed versions retain their existing skip policy.
Dynamic meshes and world text share local bounds calculation; culling retains
conservative world bounds and frozen-frustum behavior.

Each extracted view selects up to **128 point lights**. An enabled light is
culled before selection only when its entire sanitized range lies outside a
plane of the actual camera frustum. A source behind the camera can still
illuminate visible surfaces. Survivors rank by descending priority, then
increasing squared distance to the camera, then entity ID. For crowded
views, assign higher priority to lights that must take precedence. The
frustum test does not account for walls. Request shadows on lights that
need geometry to block their direct illumination.

The internal diagnostics count all point components in `totalPointLights`,
enabled ranges rejected by the frustum in `culledPointLights` and survivors
above the budget in `droppedPointLights`. The view's `pointCount` is the
number selected for shading.

World and preview cameras each own their light list. The forward graph
prepares uniforms in the fenced frame slot, including for cached views.
Up to 16 points use the camera uniforms. Larger lists use GPU storage.
Before drawing, the renderer can build screen-tile and depth-slice masks
on the graphics queue. The fragment shader intersects the masks and visits
the candidates in selection order. Heavy overlap, grids beyond the storage
budget and graphics queues without compute use the same list directly.
Both paths use the same attenuation, toon ramps and PBR material response.

Snapshot extraction keeps dense slot ordering, authoritative removal callbacks,
versioned caches and transparent depth sorting. Its registered world borrow is
detached on clear/destruction; the builder cannot be copied. Camera, geometry and
snapshot-invalidation queues share private world-scoped storage that is released
on world teardown. Feature resets clear their own queue state.

UV scrolling and flipbook animation update object uploads while preserving
visibility and draw order for unchanged geometry and cameras. The snapshot
reuses its material table until renderable state or synchronized materials
change. A change to one shadow volume refreshes that map's caster lists.
Camera turns preserve
opaque and masked batch order while updating visibility and transparent depth
sorting independently of the light's view.

### Ambient light, falloff, fog and scene exposure

Include `SceneLightingComponent.h` to set the world's lighting defaults. Lit
surfaces blend the linear RGB colors by the world-space normal's Y component.
Upward faces receive `skyColor`, downward faces receive `groundColor` and vertical
walls receive an equal mix. Both default to white. With no active directional
light, `SceneLightingComponent::ambientIntensity` scales this term. The primary
directional light supplies its own `ambientIntensity` when present. Both default
to 0.12. Active image-based lighting replaces this term. Unlit materials skip
these lighting calculations.

```cpp
auto& lighting = world.createSingleton<SceneLightingComponent>();
lighting.skyColor = {0.55f, 0.82f, 1.30f};
lighting.groundColor = {0.46f, 0.26f, 0.66f};
lighting.fogColor = {0.016f, 0.070f, 0.125f};
lighting.fogDensity = 0.068f;
lighting.bloomStrength = 0.47f;
lighting.exposureEV = 0.0f;
```

Point and spot lights accept `falloff` in [0, 1]. The default of 1 retains
inverse-square attenuation. Lower values soften the peak and spread light
farther within the same range. At 0 only the smooth range cutoff and any spot
cone apply. Extraction clamps finite values and uses 1 for non-finite inputs.

Set `PointLightComponent::castsShadows` or `SpotLightComponent::castsShadows`
to `true` to request main-view shadows. Both default to false. Eligible
lights must be selected, have positive intensity and have a range greater
than the 0.05 world-unit near plane. The two budgets are independent.

Choose `settings.rendering.lighting.shadowQuality` at startup or with
`requestApplyGraphicsSettings`. The table shows the default `ShadowQuality::High`.
`Medium` keeps these dimensions and uses one linearly filtered comparison.
`Low` uses that filter with 256 px point faces and a 512 px spot. All enabled
levels retain the same light selection. The backing images stay allocated at
full size across changes. Only a change of active resolution or invalid
contents requires new depth for otherwise unchanged casters. `Off` skips
shadow selection, caster gathering, depth draws and sampling. The lights
and their authored flags stay intact. Enabling shadows refreshes depth.

| Light | Main-view budget | Depth coverage |
| --- | --- | --- |
| Point | First two eligible points in selection order | Six 512 × 512 faces per light, packed into a 1536 × 1024 image |
| Spot | First eligible spot with outer half-angle below 90 degrees | One 1024 × 1024 image |

Other selected lights still illuminate surfaces without shadowing. Tool
previews omit shadows. A change in camera position can change which lights
qualify. Use `priority` to favor specific sources. Position each source
outside opaque geometry and leave clearance for its near plane.

Opaque, depth-writing `StandardSurface` geometry in the light frustum casts from
both sides, even outside the camera view. For ordinary meshes the whole mesh
must qualify, including its submesh materials. Model instances qualify per
primitive. Their shadows use the same placement, morph weights, skin pose
and cloth deformation as the visible surface. A single sheet can block light
without collision geometry.
The shadow pass writes depth with slope-scaled bias to reduce self-shadowing
artifacts. On High, PBR and toon shading average a 3 × 3 grid of linearly filtered
depth comparisons. The result attenuates only the corresponding light's
direct illumination. Ambient light, emission and unlit surfaces are unaffected.

Gravitas caches each light's depth image independently and updates it at
most once per frame. A point update renders all six faces. With the same
view, light volume and caster geometry and transforms, camera motion,
color changes and positive intensity flicker reuse cached depth for rigid
casters. Maps containing skinned or morphing casters refresh each frame and
once more when the last such caster leaves. Dynamic meshes must publish
geometry changes through the usual geometry version.

Set `config.graphics.startup.hdrSceneColor = true` before engine startup to
preserve bright world and particle colors in a linear RGBA16F target. This
option defaults to false. Vulkan initialization requires sampling, rendering
and blending support for that format when enabled. The main view's
`exposureEV` defaults to 0 stops and is clamped to [-10, 10], with non-finite
values reset to 0. Each additional stop doubles the scene color before the
highlight roll-off. The scene output stage combines this operation with any
resolution scaling before UI composition. Exposure affects unlit world effects
too. UI and separate tool previews retain their own output colors.

Distance fog blends lit and unlit surfaces toward linear RGB `fogColor`.
Visibility at distance `d` from the camera is `exp(-(fogDensity * d)²)`, with
density measured in inverse world units. Particles fade by the same visibility
at their center so additive particles do not add another layer of haze.

HDR scene color also requires linear filtering support for the floating-point
target. The renderer reserves a bloom image at one quarter of the scene width
and height. With `settings.rendering.lighting.bloomEnabled` (default true), positive `bloomStrength` enables a bright-pass draw into that image.
The output shader blurs the highlights and adds them to scene color before
exposure and tone mapping. The strength scales that contribution. UI and
separate tool previews bypass bloom. Both `fogDensity` and `bloomStrength`
default to zero. Negative or non-finite values disable the respective effect.

### Particle authoring and playback

Attach [`ParticleEffectComponent`](engine/modules/rendering/ecssetup/particles/components/ParticleEffectComponent.h)
to a transformed entity to play a file. For example, with an existing
transformed `entity` and the renderer particle feature installed,

```cpp
#include "ParticleEffectComponent.h"

world.addComponent(entity, ParticleEffectComponent{"resources/particles/fire.json"});
```

Gravitas binds every enabled emitter with a valid compiled program in
file order. Each has independent simulation, random state and budget
accounting. They share the entity's transform and lifetime. Removing
the component retires the whole binding. Changing `effectPath` or
successfully reloading the file rebuilds all layers, including additions
and removals. The first bind requires a readable, loadable asset and
throws `std::runtime_error` if it cannot load. A failed reload of the
same path keeps the last loaded asset. The editor previews the same
binding rules from its in-memory asset.

Use `gts::rendering::visitParticleEmitters(world, entity, visit)` from
`ParticleEffectComponent.h` to inspect the standalone emitter, if present,
then each bound layer in file order with instance overrides applied.
The visitor receives a borrowed `const ParticleEmitterComponent&` during
the call. Do not retain it or modify the world during iteration. Reading
the descriptors does not load an effect or advance playback.

Call `effect.preload(world)` on a `ParticleEffectComponent` to resolve its
file in the world's particle registry before creating an entity. It uses
the same first-load and reload rules as playback. It creates no emitters.

Set `enabled` to gate emission across the effect. `intensityScale`
multiplies each layer's intensity and `emissionStrength` scales its RGB
output. To cover a wider area, multiply local box half-extents with
`boxExtentsScale` and continuous emission rates with `emissionRateScale`.
Both default to unit scale. These multipliers preserve particle velocity,
opacity and burst counts. Optional `intensityOverride`, `tintOverride` and `velocityOverride`
replace authored intensity, base tint and initial velocity across layers
before scaling. Clear an override to restore authored values. These
controls are evaluated each update. Set `randomSeed` before binding to
choose the starting seed, with zero deriving it from the entity. Each
additional layer uses a separate deterministic stream.

Use `ParticleEmitterComponent` for one procedural emitter or supply its
`effectPath` and `effectEmitterId` to deliberately select a single layer.
`ParticleEmitterComponent.h` and `ParticleTypes.h` expose authored emission,
shape, movement, curves, bursts, flipbooks, collision and runtime-policy values.
`ParticleEffectAsset.h` owns multi-emitter descriptors, metadata, graph layout and
compiled results. `ParticleEffectAssetIO.h`, `ParticleModuleAuthoring.h`,
`ParticleGraphAuthoring.h` and `ParticleProgramCompiler.h` provide compiled asset,
module, graph and compilation operations through `gravitas_rendering`. Module
definitions, validation, parameters and descriptor conversion have separate source
files. Definition-construction helpers and shared diagnostic plumbing are private.
`gts::particles::loadParticleEffectAsset(path, asset, error)` and
`gts::particles::saveParticleEffectAsset(path, asset)` use `GtsJsonParser` for
file IO and return false on file or JSON errors. A failed load preserves the
previous asset. Pass an optional `std::string*` as `error` for load diagnostics.
Saving creates missing parent directories and uses `GtsJsonParser::replaceFile`
to preserve the existing file if writing fails.

Use `particleModuleDefinitions` and `makeDefaultModuleInstance` for authoring.
Pass the result of `findParticleModuleDefinition(typeId)` to
`findParameterDefinition(definition, parameterId)` for a parameter's label,
type, authoring bounds and defaults. A missing definition or unknown ID
returns null. Use `findParameter(module, parameterId)` for the authored value.
`ParticleModuleParameterDefinition::applicableShape` identifies dimensions
specific to one `ParticleEmitterShape`. An empty value means the parameter
has no shape restriction. Keep inactive dimensions when saving the module.
For a new emitter, use `buildModulesFromEmitterDescriptor` to initialize
modules from a procedural emitter, then call `syncParticleGraphWithModules`
to create its nodes and links. After editing parameters, call
`compileParticleEffectAsset` or assign the result of `compileParticleEffectEmitter`
to the emitter's `compiledProgram`. Check its `valid` flag and diagnostics
before using `compiledProgram.runtimeDescriptor`.

Definition pointers borrow immutable engine tables. Module/graph/emitter pointers
and references borrow their owning values and must be reacquired after mutation.
`selectParticleEffectEmitter` falls back to the first emitter when the requested
ID is absent. `bindParticleEffectEmitter(asset, path, emitter)` binds an
already loaded effect and returns false without modifying the emitter when
there is no layer. It shares the selection rule with `loadParticleEffect` and
hot reload. An empty ID selects and stores the first layer's ID. A nonempty
ID stays bound by name even while the fallback is in use, so restoring that
layer reselects it. Loading and hot reload preserve the caller's random seed and per-instance
`ParticleEmitterComponent::emissionStrength`. This linear RGB multiplier
defaults to 1 and can exceed 1 for bright HDR effects. It leaves particle
counts, opacity and timing unchanged and is independent of the saved effect.

Particle files require top-level `schemaVersion: 10`, a UUID `id`, `metadata`, `preview`
and a nonempty `emitters` array. Use the same document for one layer.
The renderer uses `textureId` for a particle or base-color texture UUID or an empty string.
Each emitter owns its unique `id`, `name`, `localSpace`, `flipbook`, `modules`
and `graph`. A module stores its stable ID, type, display name, enabled state
and a parameter object keyed by field ID. Its definition supplies field types.
Graph nodes refer to modules by `moduleStableId`. Graph layout, links, frames
and comments persist independently of compiled runtime state. One schema
covers the entire document. The loader requires the current version. Loading
and saving reject missing parameters, duplicate IDs (including comment IDs),
blank emitter or module IDs and invalid graphs. Burst times and intervals
must be nonnegative and each minimum count must be at most its maximum.
Flipbook dimensions and frame counts must be positive signed 32-bit integers.
The cell count must fit in an unsigned 32-bit integer and cover all frames.
`saveParticleEffect` builds a complete single-layer document from a procedural
emitter. Use the asset operations to preserve multiple layers and editor layout.

The renderer owns runtime particles, reload registries, budget singletons, frame
packets and the scene subinstaller behind private include paths. The emitter,
math and reload systems use paired `.h`/`.cpp` implementations; simulation and
render extraction have separate source files. Failed reload/stat operations leave
the active descriptor unchanged. With `reloadFromEffect` enabled, changing
`effectPath` or `effectEmitterId` rebinds a single emitter even when the file
versions match. Successful reloads reset live particles, emitter
time, burst counts and resource bindings. Single-emitter reloads preserve
random state. Whole effects restart from their binding seeds. Frame services
remain current-call borrows.

Simulation retains random sampling order, emission/burst timing, swap removal,
event-spawn limits, distance LOD and culling policy. With
`ParticleCollisionMode::GroundPlane`, Physics resolves each integrated point
against [the ground plane](#ground-plane-response) in the particle's simulation
coordinates (local or world according to `localSpace`). On a hit, the emitter
removes the particle if `killOnCollision` is set and spawns any collision
particles at the position before correction. Collision deaths use the hit
spawn count only. Lifetime expiry uses the death spawn count.

Disabling emission does not remove existing particles. Render-budget clipping
retains billboard-alpha, billboard-additive, mesh-alpha, mesh-additive bucket
order and importance/depth priority within each bucket. Alpha draws sort by depth;
additive billboards group by texture and additive meshes by mesh/texture, with
depth as the secondary ordering. These mechanics remain independent of game rules.

### Rendering settings and private integration

`gravitas_rendering_window_contracts` is compiled and remains independent of GLFW,
Vulkan and the rendering implementation. `validateGraphicsSettings` returns an
empty string on success or the first validation message. `resolveRenderExtent`
returns no extent for invalid output or policy values: every mode requires nonzero
output dimensions; fixed mode also requires nonzero authored dimensions; scale
mode requires a finite positive scale and rejects results beyond 32-bit extents.
Scaled dimensions round to the nearest integer and are at least one pixel.
`GraphicsSettingsApplyResult::accepted` accepts both Applied and Pending results.

Use `requestApplyGraphicsSettings` for live changes. The accepted
`GraphicsSettings::rendering.lighting` policy is read during main-view extraction
and reported in `GraphicsRuntimeState::lighting`. Disabling bloom skips the
bright-pass draw and blur while preserving scene exposure, authored strength
and final composition. Lighting changes need no output recreation. A windowed
scene extent change rebuilds scene attachments and their frame graph, retaining
the output and synchronization resources. Headless output size is fixed at startup.
Headless requests resolve the policy against the requested window dimensions
and reject a change of the resulting output size. A lighting-only change with
the same scale keeps the original size.

`gravitas_rendering_contracts` provides `RenderViewportRect` in `RenderViewport.h`.
`gravitas_rendering` provides `RenderPassVisibilityComponent::allVisible`.
`RenderViewportRect::remapPointer` accepts framebuffer-pixel
coordinates, writes clamped normalized coordinates even outside the viewport, and
returns whether the point is inside its inclusive edges. Viewport clamps retain
at least a one-pixel area. Use these values with the scene/window metrics supplied
by `RenderingControllerContext`.

`RenderingControllerContext::window` covers the current framebuffer.
`sceneViewport` is the displayed scene rectangle in those same pixels.
Both are `RenderViewportRect` values with integer `x`, `y`, `width` and
`height`. Use `sceneViewport.aspect()` for projection and
`sceneViewport.remapPointer(...)` for scene picking. A fixed render resolution
fits the scene into the window with centered bars when the aspect ratios differ.
An explicit smaller viewport such as the World pane fills its assigned rectangle.
`ScaleOutput` changes the scene's sampling resolution and keeps the full output
area even when rounding the internal dimensions.

The rendering runtime resolves the displayed rectangle at scene load and before
input each frame. Workspace requests are internal. Scene code reads the resolved
`RenderingControllerContext::sceneViewport`. The runtime's `RenderViewportFrame`
supplies the output rectangle for
camera aspect, picking, the default UI surface and final composition. The backend
maps that rectangle to the internal render target. In Assets
the rectangle belongs to the active preview. Assets and Dialogue
suspend scene execution and hide game rendering and UI. Tool workspace state
determines execution before fixed ticks and again after workspace changes
before controllers. Viewport visibility alone does not pause a scene.
The scene keeps its execution profile and mounted UI, including open modals.

Backend factories, broad resource allocation, native windows, shader paths, preview
packets and CPU lighting math are engine-private. Their include directories are
PRIVATE dependencies of the engine consumers; applications author descriptors and
request typed operations through the public contracts. `LightingFrameData.h`
retains owned frame values; extraction and environment preparation use private
compiled calculations. The remaining backend/window interfaces use paired
`.h`/`.cpp` files in place of their former `.hpp` implementations.
`BitmapFontLoader::load` requires an `IUiResourceProvider&`; grid construction and
font metrics are compiled in `gravitas_rendering`. Grid metrics normalize to cell
height. `GlyphLayoutEngine::buildWorldTextGeometry` replaces `build` for world text;
UI measurement and drawing retain byte-based glyph lookup, wrapping, alignment
and clipping. Font-file writes report close failures as well as write failures.

Vulkan context, graphics, setup and utility implementations use paired `.h`/`.cpp`
files. `gravitas_vulkan_util` provides compiled buffer/image/memory/format operations
to the private setup and backend targets. Applications select graphics through the
engine contracts; native Vulkan owners, handles and utility headers remain private.
Graphics owns its window, contexts, renderer and resize subscription. Contexts own
their instance, concrete GLFW surface, selected device and swapchain in dependency
order. Native handle queries return values and container queries return const views.
Output views borrow the current frame-output owner and require registration after
replacement. A surface-enabled context borrows a window that must outlive it.

Vulkan failures report the operation and result code. Partial setup, buffer binding,
mapping and swapchain-view creation release their acquired resources on failure.
Vertex/index uploads share the staging implementation; uniform and dynamic buffers
share checked host-visible/coherent mapping. Allocation outputs and mapped capacity
are published after successful creation/binding/mapping. Dynamic growth waits for
the device, allocates before replacing the old buffer and avoids size-doubling
overflow; both allocations can coexist temporarily. Device teardown reports wait
failures without throwing from its destructor. No device-loss recovery is promised.
GPU/queue selection and presentation fallback retain their existing policies.
Windowed output still depends on a valid GLFW surface. Headless startup omits
surface and presentation requirements.

Vulkan resource managers and texture uploads use paired `.h`/`.cpp` files in the
private backend. Resource queries expose const mesh, texture and
camera views; native texture image/memory ownership is not exposed. The backend,
descriptor pools and submitted GPU uses must outlive their resources. Camera and
sampled-image descriptor sets are released before their buffers/images; object
SSBO sets remain pool-owned. Releasing a camera invalidates its view handle
immediately. The backend retains its buffers and descriptor sets until the
last frame that could use them has completed. Set 0 binds the camera uniform buffer at binding
0 and point-light storage at binding 1. Compute can read the camera and
write masks before fragment shading. Sets 1–3 retain the object, material
and environment roles. Set 3 also binds the spotlight depth image at
binding 3 and the two point-light images at bindings 4 and 5.
Layout/pool setup and buffer/image descriptor
allocation share private implementations.

Source, cooked and in-memory textures share a graphics-queue upload path.
Each upload records both image transitions and all mip copies in one submission.
Later draws on that queue can sample the image without waiting on the CPU.
The next upload waits for the transfer fence before reusing staging memory.
Frame processing releases idle staging memory once the last transfer completes.
File reads and decoding remain synchronous. Equivalent relative and absolute
paths resolve to one file identity after cooked asset selection. In-memory
textures share a GPU resource when the decoded image, color space, normal-map
treatment and sampler match. Direct texture uploads
reject invalid dimensions, mip counts and tightly packed RGBA8 payloads. Staging,
camera/object buffer setup and sampled-image construction clean up completed
allocations when later creation or mapping fails. Map, flush and synchronization
results are checked; descriptor-set release failures are reported during teardown.
Procedural meshes share persistently mapped buffers. Vertex and index ranges
grow independently to power-of-two capacities. Replacement ranges are allocated
before the old ranges retire. Whole-upload rollback is not promised.
Retired ranges become reusable after the corresponding frame fence signals.
Released object slots are cleared or overwritten when each frame becomes writable.

Environment CPU preprocessing is separate from image ownership and cache policy.
Radiance, irradiance and specular preprocessing share cubemap traversal while
retaining sampling formulas, face/mip order and preprocessing version. The BRDF
lookup remains shared; disabled/failed environments use the black fallback, and
failed source cache keys retain the existing no-retry policy. Font atlases keep
their path-resolution, pixel-filtering and linear color-space rules; their texture manager is a
required borrow.

Renderer orchestration, scene batching/recording, frame-graph stages, output targets,
profiling and screenshot operations use paired `.h`/`.cpp` implementations behind
the private Vulkan backend. Integration owns `ForwardRenderer` directly; the unused
abstract renderer is removed. Scene/UI stages require borrowed resource services
and frame statistics; graph stage references expire when that graph is cleared.
Applications continue to use the public rendering descriptors and commands.

Attachment, framebuffer, render-pass, pipeline and shader owners also use paired
headers/sources. Native handles are read-only values; their owning objects cannot
be copied. Attachment/framebuffer construction releases completed allocations on
failure, and failed graphics-pipeline creation releases its layout and any returned
pipeline. Shader modules are temporary pipeline-construction values. SPIR-V reads
use aligned word storage and reject empty, truncated or non-word-sized files;
read/close and native creation failures are reported explicitly.

Particle setup and recording have separate compiled sources. Resource services
are required borrows; billboard/mesh variants share alpha configuration and
additive-blend setup. Depth sampler/descriptor setup cleans up on failure. Skinned
geometry, palette and placement records stay in the implementation; caches and
in-flight frame records share their ownership until the corresponding fence permits
reuse. Draw counters are read-only observations. Skinned draws require opaque,
depth-writing materials. The object descriptor set also binds shared morph
deltas and a per-frame list of nonzero weights and target offsets. Each
storage buffer must fit the device's `maxStorageBufferRange`.

Rendering runtime lifecycle/input, command dispatch and frame submission have
separate implementation sources. Its header directory is engine-private through
`gravitas_rendering_backend_access`; applications install `RendererSceneFeature.h`
and consume the published controller/command contracts. Recognized commands with
an incompatible payload remain handled without applying a change. Graphics receipt
supersession/completion, cached-world selection and scene installation order retain
their existing behavior.

Frame execution retains fence/acquire/upload/record/submit/present order, the
64-command parallel-recording threshold, batch/cache identity and draw ordering.
The frame fence resets after recording succeeds. A failed secondary recording
joins all recording jobs and propagates the error before secondary execution.
Once a frame fence signals, the renderer clears its output image association
before reusing the fence. An acquired image still waits for any outstanding
submission that uses it.
UI-only frames submit no world commands, models, particles or world camera/object
uploads. Their world visibility and extraction counts are zero. The renderer keeps
the last world snapshot available for profiles that explicitly request a cached frame.
UI geometry and particle instances use mapped buffers owned by each in-flight
frame slot. Passes that load color attachments synchronize both reads and writes.
World and preview uploads share their repeated operations. Frame-graph access
declarations require a stage reference; the former informational data-request
no-op is removed. Typed frame data is borrowed by reference until execution ends
or throws. Compile requires a clear graph after a prior successful compile, and
execution requires compilation. The graph tracks borrowed image identities,
aspects and layouts. Image allocation stays with the output and attachment owners.
Reads consume the most recent declared write or a defined import. The next write
waits for readers of that version. Declared pipeline stages and access masks also
govern synchronization when consecutive accesses keep the same layout.
The unused transient-allocation path and resource inspection accessor are removed.

Object uploads use fenced per-frame writes and flushes. Camera, geometry and
material caches retire through their owning world's teardown callbacks, without
manual consumer resets. Extractor observations are read-only; public application
APIs remain available even when this prototype has no caller for a supported
operation.

Frame synchronization, secondary command pools and mapped instance buffers clean
up partial construction; wait/reset/begin/end results are checked. Teardown drains
screenshots before releasing frame fences and reports device-wait failures without
throwing from the renderer destructor. Whole-frame recovery after native recording
or submission failure is not promised. Windowed acquire/present and headless image
selection retain their existing policies; preview/upscale filtering is unchanged.

Screenshot staging remains bounded to three slots. Capacity replacement allocates
before releasing the old buffer. GPU readback waits for the capture fence; PNG jobs
own copied pixels and paths rather than borrowing GPU state. Capture dimensions
must fit PNG dimensions/row stride, and filename reservation checks close failures.
Filename numbering, RGB/BGR conversion to opaque RGBA, capture limits and asynchronous
write diagnostics retain their existing policies. Readback completion does not
promise a successful file write. Overlay rolling statistics and page presentation
are compiled, with font acquisition retaining its original initialization order.

GLFW owns its native window through an exclusive pointer with a destroy/terminate
deleter; successful window creation is also cleaned up if later constructor work
throws. Its event bus is borrowed and must outlive the window. Key mapping is built
after GLFW initialization. Absolute pointer events use the current ratio of
framebuffer to window dimensions on each axis. A framebuffer resize refreshes
the cursor position even without a pointer motion event. Monitor-name
matching precedes a clamped monitor index, with primary-monitor fallback when no
monitor list is available. Windowed placement retains work-area/frame constraints;
borderless uses monitor dimensions and exclusive fullscreen uses requested sizes.
Headless rendering creates no GLFW window and reports no applied window mode.

## Materials

[MaterialRuntime.h](engine/modules/rendering/core/material/authoring/MaterialRuntime.h)
and `MaterialReferenceHelpers.h` expose a compiled CPU authoring surface without
Vulkan. `materialRuntime(world)` borrows/creates that world's material runtime.
Its identities and borrowed views are invalid after world teardown; reacquire
views after mutations/creation that can move storage.

| API | Effect |
| --- | --- |
| `surfaceDefinition(family)` | Get the world's built-in definition handle for a shader family |
| `createDefinition`, `createInstance`, `cloneInstance` | Create world-local material identities; cloning provides independent instance state |
| `getDefinition`, `getInstance` | Const borrowed views |
| `setInstance`, `modifyInstance` | Sanitize/update CPU values, advance versions and enqueue synchronization; callback is immediate and must not retain its mutable reference |
| `destroyInstance`, `destroyDefinition` | Reject stale/built-in identities; live instance references prevent definition destruction |
| `createSurfaceMaterial(world, descriptor)` | Unique mutable surface with the descriptor’s shader family |
| `sharedSurfaceMaterialReference`, `getOrCreateSharedSurfaceMaterial` | Share identical authored material within one world; mutations affect all its users |
| `getOrCreateSharedCookedMaterial(world, path, tint, unlit)` | Share a cooked `.gmat` variant within one world. The optional tint defaults to white and unlit defaults to false. |
| `frameState`, `lifetimeToken` | Owned read-only snapshot / weak lifetime observation, not ownership of the world |

Surface descriptors, material definitions and `defaultMaterial()` use
`MaterialShaderFamily::StandardSurface` by default. To bypass lighting, set
`SurfaceMaterialDescriptor::shaderFamily` to `MaterialShaderFamily::Unlit`.
Dynamic meshes can supply normals and tangents via `sourceAttributes` or let
Gravitas derive them from triangle winding and UVs. For a cooked material
path, `baseColor` multiplies the authored color. The asset retains its
shading unless explicitly set to unlit. Tint and shader family participate
in the shared material key.

Surface materials default to back-face culling. Counterclockwise triangles
face the viewer. A `QuadMeshComponent` faces local +Z, and mirrored transforms
reverse winding. Orient interior walls toward the occupied space. Set
`doubleSided` explicitly for thin surfaces that need both faces. Imported glTF
materials retain their sidedness. A visual asset's unlit texture override
uses the single-sided surface default.

### Water surfaces

Use [`water/Water.h`](engine/modules/composition/water/Water.h) for cosmetic
water. `gts::scene::Water` owns its `WaterAppearance` and one shape.
`PaintedWater::fill` fills a bounded XZ mask. `paint(cell, radius, erase)`
changes a disk in cell units and merges horizontal runs. A `Watercourse`
flows from first point to last and uses full bank widths. A `Waterfall`
has independent local lip and landing, a unit XZ width direction and
positive endpoint widths. Landing Y must be lower. Set fan and spray to
zero for an open drop. An optional particle ID supplies spray.

The CPU target `gravitas_composition_io` provides `Water::geometry` for
local indexed meshes and bounds. Pass the positive lengths of the placement
basis vectors for metre-based sampling. Invalid shapes throw.
`validate(catalog)` checks appearance and references. In a rendering world
call `apply(world, entity, catalog)` on a transformed entity after parenting.
Pass the previous water value on source edits to reuse geometry for material
changes. The entity owns its foam and spray. Water creates no collision.
`WaterVisualComponent::owner` identifies the source entity on both
pickable meshes. Reapply after a scale change without a previous value.
For a subtree, call `Composition::rescaleWater(world, entity, node, proposedWorld, catalog)`
before committing a validated transform. Use a null node for the composition
root. It prepares all changed meshes before publishing them, including linked
children. A preserved world scale leaves existing geometry intact.

In World and Assets use **+ Add object → Water**. New shapes use the
first normal texture in the catalogue. Choose **Flow texture** in
**Water appearance** to change it. Select a **Viewport** tool in Details.
**Paint** and **Erase** use the local waterline and a radius
in cells. Enlarge the mask to extend it, or use **Fill mask** to fill
its current extent. **Draw stream** replaces the path in one drag.
Use **Point** to move a bank pair, edit its width, insert or delete.
**Reverse flow** reverses the order including widths. For a falling
sheet use **Lip to landing**, then move either end. Pick a working plane
or visible geometry. On a level plane the initial drag retains the drop.
Local XYZ fields allow endpoints in open space. Escape cancels the stroke.
Switch to **Select** for ordinary transform and object selection.

All three node types require an `appearance` object with a normal texture
`textureId`, RGB `tint` and `deepColor`, and scalar `opacity`, `flowU`, `flowV`,
`displacement`, `turbulence`, `absorption`, `refraction` and `foam`.
The shape fields below are local to the node. Save source values only.

* `waterSurface` uses `originX/Z`, `spacingX/Z`, `cellsX/Z` (one field per
  axis), `uvScale`, `swapUV` and `runs`. Each occupied run is a zero-based
  [row, column, length] triple. Merge adjacent runs and sort by row then
  column. Use 1–1024 cells per axis and at most 262144 cells total.
* `watercourse` uses a `points` array with at least two entries, each
  containing a three-component `position` and positive `width`.
* `waterfall` uses XYZ `lip` and `landing`, `directionX`, `directionZ`,
  `width`, `landingWidth`, `arc`, `breakup`, `fan`, `spray` and optional
  particle effect UUID `sprayId`.

For a rigid mesh, author a `SurfaceMaterialDescriptor` with
`MaterialShaderFamily::Water`. Use a repeating linear tangent-space normal map
with wave height in alpha. Cook it with `--texture-role normal`. Supply UVs,
consistent winding and vertex color. RGB tints the water and vertex alpha
controls edge coverage. Include the maximum displacement in the world bounds.
Gravitas can derive missing normals and tangents for dynamic meshes.

```cpp
gts::rendering::SurfaceMaterialDescriptor material;
material.shaderFamily = MaterialShaderFamily::Water;
material.texturePath = flowTexturePath;
material.baseColor = {0.05f, 0.34f, 0.37f, 0.75f};
material.water.flowVelocity = {0.0f, 0.15f};
material.water.displacement = 0.04f;
material.water.turbulence = 0.3f;
material.water.deepColor = {0.01f, 0.07f, 0.11f};
material.water.absorption = 0.8f;
material.water.refraction = 0.015f;
material.water.foam = 0.12f;
world.addComponent(entity, gts::rendering::sharedSurfaceMaterialReference(world, material));
```

`WaterSurface` uses UV units per second for velocity, world units for
displacement and inverse view-space distance for absorption. Turbulence
and foam range from 0 to 1. Refraction scales the projected normal offset
by a fraction of viewport height, clamped to 0 through 0.1. Base color alpha
sets shallow opacity. Depth, grazing angles and foam increase opacity.
For independent edits use a unique surface and modify `MaterialInstance::water`.
The corresponding low-level texture binding is `normalTexture`.

Water requires depth writes and alpha blending. Use runtime authoring for
water. Skinned draws and cooked material files do not support this family.
The world and preview render paths sample their own opaque and masked color
and depth before drawing water, then draw remaining transparency and particles.
Refraction is limited to the active viewport and cannot show offscreen geometry
or refract other water surfaces. The renderer reuses a color and depth copy
per view after first use and skips the copies when no water is submitted.

### Toon shading

For toon shading, include `MaterialTypes.h` and `MaterialRuntime.h`. Assign a
horizontal sRGB texture to `MaterialInstance::toon.ramp`
on a lit `StandardSurface`. The middle row runs from backlit on the left through
grazing light at the center to fully lit on the right. Paint the bands and
transitions into the ramp. Clearing the binding restores the PBR response.
Unlit and vertex-color-only materials keep their existing behavior.

```cpp
auto& materials = gts::rendering::materialRuntime(world);
materials.modifyInstance(material, [](MaterialInstance& instance)
{
    auto& toon = instance.toon;
    toon.ramp = MaterialTextureBinding::assetPath("textures/satin_ramp.png");
    toon.rimColor = {0.15f, 0.26f, 0.40f};
    toon.highlightStrength = 0.6f;
    return true;
});
```

The same directional, point and spot lights, attenuation and shadow maps feed
both shading models. PBR skips direct lighting when the surface faces away
from the light or viewer. Toon materials still sample the dark end of the ramp
under backlighting. Toon shading compresses overlapping direct highlights
before adding the ordinary ambient, environment and emissive terms. A positive
`bandOffset` moves the lookup toward the lit end of the ramp (range −1 to 1).
`highlightThreshold` (0 to 1) controls the highlight's angular width around
the half vector. Higher values narrow it. `highlightSoftness` (0.001 to 1)
softens its edge. Roughness reduces `highlightStrength` and metallic tints it.
`rimColor` adds a linear view-dependent edge color. Higher `rimPower` (0.1
to 64) narrows the edge. Both accents default to zero strength. These are
runtime material properties. Existing cooked material and model formats
remain unchanged.

For example, inside application presentation setup with an existing `world`,
`entity` and `SurfaceMaterialDescriptor descriptor`, include `ECSWorld.h`,
`MaterialReferenceHelpers.h` and `MaterialReferenceComponent.h` explicitly:

```cpp
const auto material = gts::rendering::createSurfaceMaterial(world, descriptor);
world.addComponent(entity, MaterialReferenceComponent{material});
```

Use `modifyInstance` for subsequent semantic edits; never mutate a const view or
drain internal dirty queues. The engine owns texture realization, backend handles
and material cache registries. A descriptor path ending in `.gmat` uses the cooked
material route rather than being interpreted as an image. Material load failures
remain explicit diagnostics/exceptions. Handles cannot be persisted or reused
in another world, even if their numeric values happen to match.

Material value operations and frame-data lookups are compiled in
`gravitas_material_frontend`; ordinary definitions live in `MaterialTypes.cpp`.
The frame packet's lookup index is private; use `clear`, `reserve`, `upsert` and
`find` to maintain it. `MaterialFrameState` remains an owned observation used by
model extraction and rendering. Its IDs/packed parameters do not grant allocation,
upload or mutation access to a live renderer.

Mutable `MaterialGpuState`, texture-cache records and synchronization results are
private implementation types. The runtime exclusively owns its GPU cache and
destroys it out of line. One private world registry owns the lazily created
material runtime and shared surface cache, and clears both on world teardown,
including CPU-only worlds. Applications do not access or reset that registry.

Texture synchronization preserves base-color, emissive and toon ramp sRGB interpretation and
linear data maps, cached texture reuse and role-specific fallback requests.
A nonzero resolved texture ID is used directly; without a resource provider,
synchronization retains previously resolved IDs. `modifyInstance` edits the live
CPU instance: its callback must return `true` when it changes values; returning
`false` does not roll back writes. The callback must neither retain its reference
nor create/destroy material storage while that borrow is in use.

## Models, instances and animation

[GtsModels.h](engine/modules/model/public/GtsModels.h) is the application entry
point. During scene setup, `modelInstances(world, ctx)` configures access to
engine-owned realization services. Later `modelInstances(world).create(handle)`
creates an owned occurrence; it is a world creation service, not a registry of
mutable application instances. Do not construct/import/cache models yourself to
get around this API.

Inside scene/presentation setup, this fragment attaches a static or animated
model after checking both load and instance creation. Include `GtsModels.h`,
`ECSWorld.h` and the standard `<stdexcept>`, `<memory>` and `<utility>` headers:

```cpp
const auto loaded = requestGtsModel(ctx, GtsModelRequest{"resources/models/actor.glb", {}});
if (!loaded.succeeded())
    throw std::runtime_error("Actor model load failed; inspect loaded.diagnostics()");
auto created = modelInstances(world, ctx).create(loaded.handle());
if (!created.succeeded())
    throw std::runtime_error("Actor instance creation failed; inspect created.diagnostics");
world.addComponent(entity, ModelInstanceComponent{
    std::shared_ptr<GtsModelInstance>(std::move(created.instance))});
```

Replace the path with existing content and report the supplied diagnostic list
in the host's error UI/log. `GtsModelRequest::requiredCapabilities` can require
`geometry`, `hierarchy`, `animationHierarchies`, `skinBindings` and `animations`. A static
definition cannot satisfy an animated request. `GtsModelRequestResult`
exposes `succeeded()`, immutable `handle()` and `diagnostics()`.

`gravitas_model_contracts` owns the compiled request/result and clip-reference
operations; `gravitas_model_frontend` includes it transitively. Its capability
predicate requires every requested flag and permits additional available features.
`handle()` and `diagnostics()` borrow their owning result; copy a handle to retain its resource.
The engine's model registry/realization context is private. Applications request
models and create occurrences through `GtsModels.h` without accessing those services.
Loading and realization caches, cooked definitions, realized geometry/material
associations and palette state also have private engine include paths. The world
creation service is configured through `modelInstances(world, ctx)`. The host
supplies caches and resource providers that outlive the world. The service
does not retain the frame context or its frame-scoped services.
It is world-owned and noncopyable; retain instances, not the borrowed service.

The handle is a shared immutable `GtsModelResource`. Instance creation returns a
`unique_ptr<GtsModelInstance>` plus diagnostics. `ModelInstanceComponent` uses
shared ownership to keep the mutable occurrence stable across ECS component copies;
create a different instance for each actor requiring independent animation.
Sharing a model handle shares content/geometry, not independent playback state.

`findGtsModelClip(handle, name, optionalHierarchyUse)` resolves a unique name and
checks compatibility with the specified use. References belong to one model
resource. `GtsModelClipReference::durationSeconds()` returns the authored duration
at normal speed. Applications choose semantic names and query `gtsModelHierarchyUseCount(handle)`.
An ordinary animated prop has one hierarchy use at index zero.

`listGtsModelClips(handle)` returns one `GtsModelClipInfo` per playable clip
in resource order. Each entry owns its authored `name` and the indices of
its `compatibleUses` in ascending order. Pass any one of these indices and
the entry's `reference` to `play`. Keep the model alive while using references.
Use `reference.index()` to distinguish empty or duplicate names within the
model and `reference.durationSeconds()` for the timeline. An empty handle or
a model without compatible clips gives an empty list. Loading validates each
clip against each hierarchy use once. Discovery, lookup and playback share
these results, so switching clips does not scan keyframes during a frame.

`play(use, clip, options = {})`, `seek(use, timeSeconds)`, `stepSample(use, reverse)`,
`stop(use)` and `updateAnimations(deltaSeconds)` return status and diagnostics.
`GtsPlaybackOptions` defaults to speed 1, looping,
forward playback and no restart. Select a one-shot with
`instance.play(use, clip, {.looping = false})`. Advance the instance once per
frame with elapsed seconds. Check `instance.animationOccurrences()[use].playback().completed`
for a valid use. One-shots hold the endpoint until stopped or replaced. Reverse
playback starts at the end and finishes at zero. Selecting the same clip and
policy preserves progress, including a held endpoint. Changing the clip or policy
or passing `.restart = true` starts a fresh traversal. Speed must be finite and
nonnegative. Zero speed holds the current sample during updates.

Set `GtsPlaybackOptions::blendSeconds` to a finite, nonnegative duration
to blend from the current pose when starting a new traversal. The default
is zero. First selection, zero speed and zero-duration clips cut immediately.
Changing only the blend duration leaves the current traversal alone.
The incoming clip starts immediately. The blend advances in elapsed seconds
and ends by the end of a one-shot. It interpolates local translation, scale
and morph weights linearly and takes the shortest arc for rotation before
composing the hierarchy and skin palettes. Interrupting a blend starts from
the last published pose. Seeking, stepping and stopping cancel the blend.

`seek` samples the active clip on one hierarchy use at an absolute time in
seconds. Supply a finite value in the inclusive range from zero to the clip
duration. A zero-duration clip accepts only zero. Seeking preserves speed,
direction and looping. Both endpoints are accessible even on a loop. A
one-shot completes at its directional endpoint and seeking away from that
endpoint clears completion. Further updates advance from the sampled time.
Invalid uses, missing active clips, invalid times and evaluation failures
leave the instance unchanged.

`stepSample` seeks to the nearest distinct key time across all tracks of the
active clip. Pass `true` for the preceding time or `false` for the following
time. It compares times at pose sampling precision and stops at zero or the
clip duration even when looping. Like `seek`, it preserves playback direction,
speed and looping. The caller decides when to resume advancing the instance.

`GtsAnimationOccurrence::seekRevision()` increments on each successful
`seek`, `stepSample` or `stop` for that hierarchy use. It stays unchanged
during playback, looping and clip selection. Cloth uses this distinction
to discard motion after explicit timeline jumps.
`cutRevision()` increments on immediate clip selection or restart, including
the first selection. A blended selection leaves both revisions unchanged.

Entity `TransformComponent` remains authoritative placement; an instance has no
second world transform. Generic extraction combines it with model hierarchy,
materials and static, rigid animated or skinned occurrence state. The application neither builds
skin palettes nor uploads bone matrices. Material overrides are per slot or
model-wide and must belong to the same live material runtime; teardown invalidates
associations even if a shared instance object survives. Rebinding is explicit.

`ModelInstanceComponent::tint` defaults to white. Rendering applies it to
the base color of every rigid and skinned part after resolving material
overrides. It leaves the material bindings and animation state intact.

`instance.appearanceParts()` borrows the model’s visible node and material
catalogue in draw order, including parts currently switched off.
`instance.setAppearance(appearances, variant, preview)` resolves the selection
before replacing instance-local styles. The optional temporary color source
overrides the resolved colors. Hidden ranges skip both camera and shadow
submission. Animation, transforms and world material handles are unchanged.
Flat meshes with `useMeshMaterials` accept `StaticMeshComponent::partStyles`
in submesh order. An empty list selects the original appearance.

`instance.materialBindings()` returns an owned list of `GtsModelMaterialBinding`
values (declared in `GtsModelInstance.h`), one entry per assigned
logical slot, or an empty list when the material scope is invalid. Each entry
contains the opaque `slot`, its current world-local `material` handle including
overrides, and the original `sourceName` for embedded materials. External
references and unnamed materials have an empty name. To restyle one instance,
copy the material through the owning runtime and pass the new handle, slot and
runtime lifetime token to `setMaterialOverride`. Editing the original handle
affects all instances sharing it.

`instance.materialSlot(occurrenceIndex, primitiveIndex)` returns an optional opaque
slot token after checking this instance's realized geometry. Invalid indices and
unassigned materials return no token. Tokens cannot be constructed from copied
material associations. Both override overloads require a live material handle and
the owning material runtime's lifetime token. Slot overrides precede the model-wide
override. `modelInstances(world).rebindMaterials(instance)` realizes the current
world's association, reports diagnostics and applies it explicitly; a change of
material scope clears previous overrides. Geometry/material/palette access used by
render extraction is private to the engine.

`animationOccurrences()` borrows the instance’s occurrences. `animationOccurrence(use)`
returns a weak reference whose `get()` becomes null after instance destruction;
its borrowed view and pose remain main-thread observations. Updates preserve
occurrence addresses and publish staged time/pose/palette changes only after every
evaluation succeeds.
`play` validates the selected clip against its hierarchy before binding it.
Instance creation checks skin bindings against the default pose. Playback reuses
these associations while sampling fresh poses and computing palettes each update.
`stop(use)` restores the default pose. The parent instance retains the immutable
definitions referenced by these views.

For CPU animation consumers, `gravitas_model_animation` supplies owned pose
evaluation results and explicit playback state. `evaluateGtsAnimationPose` accepts
finite time in inclusive `[0, duration]`; it neither wraps nor clamps. Stored key
values are retained at exact key times. Between keys, step holds the left value,
linear rotation uses shortest-arc spherical interpolation, and cubic interpolation
uses authored Hermite derivatives scaled by segment duration. Cubic quaternion
signs remain authored; only the interpolated result is normalized. Interpolation
uses double intermediates and reports nonfinite/invalid results without a partial
pose. Sampling types and helpers are private to the capability.

`GtsAnimationTarget::MorphWeights` uses a packed `std::vector<float>` in
`GtsAnimationTrack::values`. Each key stores one weight per target in mesh
order. Cubic keys store three consecutive blocks in that order, first the
incoming derivatives, then the values and finally the outgoing derivatives.
Weights are finite and signed. Sampling preserves values outside [0, 1].
`GtsAnimationPose::morphWeights` is empty for hierarchies without morphs.
Otherwise it has one entry per pose node. Each entry starts with the node's
`defaultMorphWeights` and keeps them when the clip has no weight track there.

`advanceGtsAnimationPlayback` requires a selected clip and finite, nonnegative
time, speed and delta. Zero-duration clips evaluate at zero. Loops wrap and
one-shots clamp to the endpoint for the selected direction. Pose, time and
completion publish together after evaluation. Invalid inputs or evaluation
errors throw. Use the instance methods above for resource-scoped playback.

For repeated CPU sampling of immutable definitions, include `GtsAnimationPlayback.h`
and `GtsAnimationClipValidation.h`. Call
`GtsAnimationClipBinding::bind(hierarchy, clip, validation)` with lvalues and a
`GtsAnimationClipValidationResult`. It replaces the validation result and returns
an empty optional on failure. The binding borrows both definitions. Keep them
alive at stable addresses and unchanged for the lifetime of every binding copy.
`binding->advance(playback, deltaSeconds)` uses the same timing, sampling and
error rules as `advanceGtsAnimationPlayback` and reuses the initial validation.
For a single blended sample, pass `&sourcePose, weight` as the last two
arguments. Weight is the incoming clip's fraction in [0, 1]. Below 1 the
binding requires a valid source pose for this hierarchy, borrowed during the
call. An invalid weight or required source throws `std::invalid_argument`.
`binding->seek(playback, timeSeconds)` applies the absolute time and completion
rules of instance seeking. It requires a selected clip and finite nonnegative
speed. Invalid requests and evaluation errors throw before publication.
The caller still owns playback state and selects the corresponding clip index.

`gravitas_skin_palette` evaluates skin-local matrices as the model-space
pose matrix multiplied by each slot's authored inverse bind. It validates binding
and pose contracts first, omits world placement and returns no partial palette.
Pose/palette results own their values; getters borrow the result. Result operations
are compiled, and numeric validation shares the existing finite/affine/unit checks
without changing tolerances or diagnostic order.

`GtsSkinPaletteEvaluation.h` also provides
`evaluateGtsSkinMatrices(modelTransforms, joints)` for previously matched
model-space matrices and joint slots. Both spans are borrowed during the call.
The caller guarantees a common hierarchy and valid affine inputs. Empty joint
lists, out-of-range indices and nonfinite products return diagnostics without a
partial palette. Use `evaluateGtsSkinPalette` to validate a pose and binding
against a hierarchy before using them together.

Transform animation is a separate fixed-step feature. Link its compiled target,
default-construct `TransformAnimationComponent`, set its public mode/settings values
and use `enableMode`/`disableMode` as needed. `installAnimationFeature(scene,
selection, group)` guards scene installation; the world overload appends a system
on every call and configures default execution selection only if absent. Register
it before transform resolution and consumers. The first enabled tick captures the
local transform, then translation/scale use sine offsets and rotation adds its
Euler-rate offset from that basis. Disabling freezes elapsed state; only changed
transforms are marked dirty. Elapsed time, captured values and the system itself
are private implementation details; `TransformAnimationSystem.hpp` is removed.

Canonical authoring/import values live in `GtsModelAsset.h`, `GtsVertexAttribute.h`,
`GtsAnimationHierarchy.h`, `GtsSkinBinding.h` and `GtsAnimationClipAsset.h`. Validators
never repair or mutate those values. `GtsModelValidation.h` provides primitive,
material, complete-asset and bound-primitive skin checks; the former
`GtsModelSkinValidation.h` declarations are consolidated there. Diagnostics retain
deterministic traversal order, field locations and existing tolerances. Validation
results report validity through an empty diagnostic list.

`GtsModelAsset::hierarchyUses` lists `GtsModelHierarchyUse` occurrences. Each retains
a shared immutable `GtsAnimationHierarchy`. A populated `modelNodeIndices` maps each
pose index to its model node. Each `GtsAnimationTrack::nodeIndex` selects a pose
node. Transform channels require TRS defaults. Morph weights can also animate
on nodes with fixed matrices, which retain their exact form.

`GtsModelPrimitive::positions()` borrows the `Position[0]` vec3 stream and
returns an empty span if it is absent or has the wrong type.

`GtsModelPrimitive::morphTargets` stores ordered `GtsMorphTarget` records.
Each supplies `positionDeltas`, `normalDeltas` or both. Present streams contain
one finite vector per base vertex. Omitted streams contribute zero. Normal
deltas require base normals. `validateGtsModelMorphLayout(mesh)` checks that
all primitives in a mesh share a target count. Complete asset validation and
both geometry preparation profiles include this check.
Each model node with morph targets maps to one pose node with the same number
of default weights. A skinned mesh uses the same pose for weights and joints.

Hierarchy compatibility retains an immutable snapshot of ordered node IDs,
parents, exact stored transforms and default morph weights. Names are ignored.
Quaternion signs and TRS/matrix alternatives remain significant. `nodes()` and
a compatibility result's accessors return borrowed const views. Invalid
compatibility descriptors never match.
Model skin associations select a hierarchy use explicitly. Finite-value,
affine-matrix and unit-quaternion checks are shared private implementation details.

`hasGtsModelDiagnosticSeverity` checks a borrowed diagnostic span for the requested
severity. Import and preparation results use it for warning/error observations;
successful results own their products, and product/diagnostic accessors borrow the
result. `GtsModelImportResult::success` validates the complete bundle before
publishing it. Warnings retain products; errors discard them. A successful bundle
may contain associated assets without a primary model, so check `asset()` separately.

Static/skinned preparation consumes validated triangle lists. Both retain authored
normals while generating missing geometry attributes. Skinned preparation requires
a binding and reduces more than four positive influences to the strongest four,
preserving numeric-set/component order for ties before renormalizing. Preparation
results report reductions and ignored streams through diagnostics.
`GtsPreparedStaticMesh::morphTargets` and `GtsPreparedSkinnedMesh::morphTargets`
use the combined vertex order across primitives. Preparation fills omitted
deltas with zero. Use a model instance for morph geometry, including rigid
meshes with default weights. Assets that require a pose cook to a model
bundle and cannot be loaded as flat meshes.
Parser records, TinyOBJ adapters and primitive preparation helpers are private
to the engine.

Rendering owns model frame extraction. Its compiled extraction operations validate
instance/material lifetimes and publish an entire instance or diagnostics, without
evaluating animation. A rigid occurrence uses the evaluated model-space transform
for its mapped node, including parent motion. Static geometry retains its authored
transform. Each occurrence snapshots its current morph weights once for all
its primitives. Instances share immutable target geometry. The vertex shader
adds the weighted position and normal deltas in local space before applying
the rigid transform or skinning. Skinned meshes consume the palette without
a second node transform. A [cloth surface](#cloth-surfaces) adds model-space
displacement after skinning and rotates the normal and tangent frame before
world placement.
Main-view frustum culling tests each model occurrence using its current placement.
Signed morph weights expand the local bounds using each target's displacement
range. Skinned bounds enclose the transformed bounds of all contributing
joints after this adjustment. Active cloth expands these bounds by the maximum
absolute displacement on each axis transformed through the placement basis.
Disabling or freezing frustum culling applies to models too. Culling only
affects submission.
Continue advancing off-screen instances that need to progress through their clips.
Frame values retain immutable geometry, material observations, morph weights,
skin palettes and cloth corrections. Frame services stay with the caller.
Applications author instances through the model API.

## Physics contacts

[installPhysicsFeature](engine/modules/physics/scene/PhysicsSceneFeature.h)
accepts a scene, controller context, default selection and simulation group.
Integration supplies Gravitas's Physics group; the module owns concrete world
construction, transform preparation and fixed-step registration. Repeated scene
installation is guarded until scene reset.

`findScenePhysics(scene)` in
[ScenePhysics.h](engine/modules/physics/contracts/ScenePhysics.h) returns an
optional borrowed `IGtsPhysicsModule*`; `requireScenePhysics` returns a borrow or
throws `std::logic_error`. Const-scene overloads return const access. Lookup does
not install or own physics. Applications use const access to read
`getCollisions()` or [sweep a sphere or capsule](#shape-sweeps). The contracts
target compiles scene/context access and remains available without the physics
implementation. The concrete world, simulation system, scene binding and profiling
state are private; install the feature instead of including their headers.

Attach `PhysicsBodyComponent` and [ColliderComponent](engine/modules/physics/contracts/ColliderComponent.h)
to an entity with a transform. Each entry in `shapes` has its own local pose and
role. For example, a static counter can have a solid box and a trigger in front.

```cpp
ColliderComponent collider;
collider.shapes.push_back({gts::physics::Box{{1.2f, 0.9f, 0.6f}},
                           gts::physics::ColliderRole::Solid, {0.0f, 0.45f, 0.0f}});
collider.shapes.push_back({gts::physics::Capsule{0.3f, 1.8f},
                           gts::physics::ColliderRole::Trigger, {0.0f, 0.9f, 0.7f}});
gts::physics::setStaticColliders(world, entity, INVALID_ENTITY, collider.shapes);
```

`gts::physics::setStaticColliders(world, entity, parent, shapes)` installs or
replaces static collision on an entity with a local transform. Pass its current
or intended parent, or `INVALID_ENTITY` at the world root. The operation checks
all shapes against the composed transform before changing the entity. An empty
list removes both components. A dynamic body rejects the operation.

[gts::physics::ColliderShape](engine/modules/physics/contracts/ColliderShape.h)
stores `geometry`, `role` (default `Solid`), a local offset `position` and XYZ
`rotation` in radians following `TransformComponent`. Both pose vectors default
to zero. `Box::size` gives full side lengths. `Sphere` takes a radius. `Capsule`
takes a radius and a tip-to-tip height along local Y. The height must be at least
the diameter. Equality produces a sphere. Call `validate()` without a scene to
check for finite values, positive dimensions and valid capsule proportions.

`shape.fitToBounds(minimum, maximum)` takes an axis-aligned box in model
space before placement scale. It centers the current shape, resets its
rotation and preserves its type and role. A box takes the full dimensions.
A sphere uses the longest side as its diameter. A Y capsule uses the larger
of X and Z as its diameter and the larger of that diameter and Y as its
height. These fits match axis extents and can leave corners outside a round
shape. Invalid bounds or an invalid result throw `std::invalid_argument`
and leave the shape unchanged.

`shape.localBoundsTransform()` returns the local pose with full dimensions
as scale. Include `TransformComponent.h` from `gravitas_transform` to use
the result. `shape.resizeAxis(axis, length)` sets one full length along
X, Y or Z (0, 1 or 2). A box changes one side. A sphere changes diameter
on all axes. A capsule changes height along Y or diameter along X and Z.
Invalid axes or dimensions throw `std::invalid_argument` without changing
the shape.

Each fixed tick clears the previous contacts and resolves the shapes against
their entity's `WorldTransformComponent`, including inherited scale and rotation.
Boxes and triangle meshes allow independent scales along their axes. Spheres and capsules require
uniform scale. Reflections are supported. Invalid shape values, non-finite or
non-affine transforms, zero scale, shear and unsupported scaling throw
`std::invalid_argument` during resolution.

Use `shape.validatePlacement(worldMatrix)` to check a proposed pose ahead of
simulation. For a live subtree, `gts::physics::validateColliderHierarchy(world,
root, parent, local)` checks the root at the proposed local transform under
`parent` and follows its descendants. Pass `INVALID_ENTITY` for a world-space
root. Neither check mutates the world. The contracts target supports both
operations with simulation disabled.

`PhysicsBodyComponent::dynamic` defaults to true. Physics skips empty shape lists,
pairs of static bodies and shapes on the same entity. It checks aggregate bounds
before testing individual shapes. Touching counts as contact. `getCollisions()`
reports each overlapping entity pair once in ECS traversal order. On each
`CollisionEvent`, `hasSolidContact` means two solid shapes touched.
`hasTriggerContact` means at least one overlapping shape pair involved a trigger.
Both flags can be true. Overlaps persist in the results on every tick they occur.
Contacts are world-local and valid until the next physics update or scene reset.
Check entity liveness and deduplicate gameplay effects before retaining work.
Physics dispatches no ECS events. Bodies keep their authored poses unless
they opt into [kinematic walking](#kinematic-walking).

For geometry on a specific pair, call
[`gts::physics::queryColliderContact(a, worldA, b, worldB)`](engine/modules/physics/queries/ColliderContact.h)
with two `ColliderShape` values and their entity world matrices. This uses the
same placement validation and narrow phase as simulation. It works without a
scene, ignores solid and trigger roles and returns a `ColliderContact` by value
even when the shapes are apart. Invalid placements throw `std::invalid_argument`.

- `pointA` and `pointB` are world-space points on the respective surfaces.
  For separated shapes they form a closest pair.
- `separation` is the positive gap, zero for touching, or negative penetration.
  The simulation's float tolerance rounds a tiny positive gap to zero while
  keeping both points on the original surfaces.
- `normal` is a world-space unit vector from A toward B. For penetration,
  translating B by `normal * penetrationDepth()` brings the points together.
  `penetrationDepth()` is zero for touching or separated shapes. Where several
  directions or point pairs are equally valid, the query returns one of them.

### Shape sweeps

Call [`physics.sweep(shape, world, displacement, ignore)`](engine/modules/physics/contracts/IGtsPhysicsModule.h)
on the scene's physics module. Pass a `ColliderShape` containing a `Sphere` or `Capsule`,
its starting entity world matrix and a finite world-space translation
(`glm::dvec3`). Orientation and scale stay fixed. Pass the moving entity as
`ignore` to skip its whole body. The default `INVALID_ENTITY` skips none.

The query uses the shapes resolved by the latest Physics tick. Static and
dynamic obstacles stay at those poses until the next tick. Before the first
tick or after failed shape collection the scene has no queryable bodies.
The query leaves transforms and collision events unchanged.

The result is `std::nullopt` for a clear path or a moving trigger. Solid
moving shapes ignore triggers and test boxes, spheres, capsules and individual
mesh triangles. The earliest [`SweepHit`](engine/modules/physics/contracts/SweepHit.h)
identifies the obstacle by `entity` and zero-based `shapeIndex`. Its
`fraction` lies in [0, 1], including an impact at the endpoint. The shape
travels `fraction * displacement` to reach the world-space contact `point`
on the obstacle. The unit `normal` points out of the obstacle.

An initial overlap returns fraction zero and positive `penetrationDepth`,
even for zero or outward motion. The deepest initial contact wins. Physics
treats penetration within float roundoff as touching. A touching start
blocks only inward motion and has zero depth. Tangential motion is clear.
Unsupported moving shapes, invalid geometry, placement or displacement throw `std::invalid_argument`.
Failure to converge within the iteration limit throws `std::runtime_error`.

### Kinematic walking

Attach [`KinematicWalkerComponent`](engine/modules/physics/contracts/KinematicWalkerComponent.h)
to one root entity with a `TransformComponent`, a dynamic `PhysicsBodyComponent`
and a `ColliderComponent` containing one upright solid capsule. The existing
collider defines the radius, height and local offset. Removing the walker
component stops walking and leaves the collider in place.

Before Physics, set `desiredVelocity` to a finite pair of world X and Z
velocities in metres per second. It persists across fixed ticks. Zero input
still allows gravity, ground tracking and overlap recovery. Obstacles stay
at their resolved poses during the move. The walker ignores its own body
and passes through triggers.

The capsule foot supplies the height reference. Set `maxSlope` in radians
above horizontal (default 45°, valid from zero up to but excluding 90°).
`maxStepHeight` is a nonnegative distance in metres (default 0.25).
Physics checks overhead and forward clearance with the full capsule and
compares the old and proposed support heights before accepting a step.
It follows walkable ground downhill and can step down by the same limit.

After Physics, `support` is a `gts::physics::WalkerSupport` value.

- `Walkable` means the walker can stand still or follow the surface.
- `Steep` allows sliding downhill and movement across the slope. Input
  into the slope cannot drive the walker up it.
- `Unsupported` means the walker is clear of the ground.

Gravity accelerates the walker downwards at 9.81 m/s² on steep surfaces
and in the air. Physics maintains `fallSpeed` in metres per second and
clears it on walkable ground. Preserve it between ticks. Reset it to zero
when placing a walker that should start from rest.

Each tick uses [capsule sweeps](#shape-sweeps) to recover from penetration,
advance to the first solid impact and slide the remaining displacement along
the surface. Physics stops at the sixth sliding impact. It allows up to
eight penetration corrections each for the starting and final poses.
If recovery fails, it keeps the starting pose, reports `stuck == true`
and clears velocity, support and fall speed. A wall stopping movement
at a clear pose leaves `stuck` false.

Read `actualVelocity` after Physics for the world-space change in position
divided by the fixed timestep, including recovery. Physics publishes the
transform and updates affected colliders before reporting contacts.
Trigger contacts describe the final pose. A trigger crossed entirely in one
tick can have no contact at that pose.

Multiple walkers, invalid body or transform setup, invalid terrain settings,
negative fall speed, non-finite input and
nonpositive or non-finite timesteps throw `std::invalid_argument`. A result
outside the transform or velocity range throws `std::overflow_error`.

### Directed trigger crossings

After Physics, `KinematicWalkerComponent::path` contains the root's
world-space positions for that tick, in travel order. It includes the
start, bends at impacts, accepted steps and the final resolved pose.
Clearance probes contribute no points. A stationary walker has one
position and a stuck walker has an empty path. Read it before the next
tick or removal of the component.

Use [`queryTriggerCrossing`](engine/modules/physics/queries/TriggerCrossing.h)
to test this path or a planned segment against a box trigger.

```cpp
const auto crossing = gts::physics::queryTriggerCrossing(trigger, triggerWorld, walker.path);
```

Pass the trigger's `ColliderShape`, its entity world matrix and a span of
world-space `glm::dvec3` points. Physics tests each segment against the
finite XY rectangle through the box centre. The first crossing returns
`gts::physics::TriggerCrossing::PositiveZ` or `NegativeZ` in the box's local
axes. The plane belongs to the positive side, so consecutive segments
sharing an endpoint on it count a through crossing once. A miss or fewer
than two points returns `None`. This point-path query ignores box thickness
and walker radius. It works even when both ends are outside the volume.
Invalid placements, non-box or non-trigger shapes and nonfinite points
encountered during the query throw `std::invalid_argument`.

### Static triangle surfaces

Use [`gts::physics::TriangleMesh`](engine/modules/physics/contracts/TriangleMesh.h)
for a two-sided surface. A mesh can be part of a static solid or trigger.
It can contact boxes, spheres and capsules. An opening remains passable even
when the mesh bounds cover it. The query returns the closest triangle when
separated and the deepest individual contact when overlapping. The depth
describes that triangle alone. A corner may have several constraints.
Dynamic mesh bodies and mesh-to-mesh queries throw `std::invalid_argument`.

For [authored meshes](#authored-colliders), composition binds the geometry.
For an in-memory shape, construct `TriangleMesh(positions, indices)` with
a vector of finite `glm::vec3` positions and a span of `uint32_t` triangle
indices. Empty, incomplete, out-of-range or zero-area triangles throw
`std::invalid_argument`. Construction builds an immutable local bounding
volume hierarchy (BVH). Copies share it and compare by shared identity.
For a bound mesh, `mesh.refitted(positions)` returns a new immutable mesh
with the same triangles and updated BVH bounds. Supply one finite position
per original vertex in the same order. An unbound mesh, a count mismatch
or invalid geometry throws `std::invalid_argument`. Existing copies retain
their positions and bounds. Construct a new mesh when connectivity changes.
`triangleCount()` returns zero for an unbound mesh. Installation, queries
and outlines require bound geometry. The local pose moves the mesh origin.
`localBoundsTransform()` returns that pose at unit scale. `fitToBounds` and
`resizeAxis` reject meshes. Scale the placement instead.

[`gts::physics::raycastTriangleMesh(shape, world, origin, direction, maxDistance)`](engine/modules/physics/queries/PhysicsRaycast.h)
returns the nearest `MeshRayHit` within the inclusive range or `std::nullopt`.
The world-space `point` and `distance` use the normalized ray. The unit
`normal` faces against it. Supply a bound mesh, finite world-space origin,
finite nonzero direction and finite nonnegative range. Invalid inputs throw
`std::invalid_argument`. Coplanar rays have no crossing. When multiple
triangles hit at exactly the same distance, the lexicographically smallest
vertex index triple supplies the normal, independent of BVH ordering.
`rayBoundsEntry(origin, direction, minimum, maximum)` returns the first
nonnegative parameter in an axis-aligned box or `std::nullopt`. It preserves
direction length so a transformed ray retains its original parameter.

`gts::physics::appendColliderOutline(shape, worldMatrix, lines)` in
[PhysicsDiagnostics.h](engine/modules/physics/diagnostics/PhysicsDiagnostics.h)
uses the same validation and transform rules. It appends world-space
`ColliderLine` endpoints to the caller's vector without requiring a renderer.
Mesh outlines emit each undirected pair of vertex indices once. Interior
triangle edges remain visible.

Diagnostics use `gts::physics::recordPhysicsDebugProfile(physics, colliderCount,
segmentCount, debugRenderMs)` to record the latest drawing counts and timing for
the periodic simulation log. This operation leaves contacts unchanged and ignores
other `IGtsPhysicsModule` implementations. Controller-context physics is an
optional borrow for the current call.

### Ground plane response

Construct [`gts::physics::GroundPlane`](engine/modules/physics/contracts/GroundPlane.h)
with `height`, `bounce` and `damping`. Call `plane.resolvePoint(position, velocity)`
with two `glm::vec3` values in the same coordinate system as the plane.
At or above the plane the call returns false and leaves both values unchanged.
Below it the call returns true and moves the point up to the plane. Vertical
velocity becomes `abs(velocity.y) * bounce`. The X and Z velocities retain
the fraction specified by `damping`. Construction clamps negative bounce to
zero and limits damping to the range [0, 1].
This operation needs no scene physics installation and creates no ECS contacts.

## Retained UI and narrative

UI authoring follows **surface → layer → mount → composition → widget → node**.
[UiComposition](engine/modules/rendering/core/ui/UiComposition.h) provides
`build`, `update`, `onEvent` and `destroy` callbacks with a borrowed
`UiCompositionContext`. `UiSystem::mountComposition(unique_ptr, desc)` transfers
ownership; keep its `UiCompositionId` to update/rebuild/destroy it. Destroying a
composition releases mount focus/navigation/drag-drop/callback state. UI handles
belong to the active document/surface/mount, not the application's saved data.

Serialized UI assets, widget definitions, package manifests and localization
catalogs require an explicit integer `schema` equal to 1. Parsing reports an
unsupported schema through validation. Serialization throws `std::invalid_argument`
for an unsupported schema. Widget and package `version` fields identify content
revisions independently of the schema.

Use reusable `UiWidget`/`UiWidgetAsset` controls, `UiTheme` tokens and container
layout: Stack, Grid, Dock, Scroll, Constraint, Aspect and Overlay. Handle retained
`UiEvent` in compositions/widgets. Engine services own hit testing, pointer
capture, focus, navigation, modal routing and drag/drop mechanics. Raw nodes and
coordinate layouts are lower-level bridges for specialized visuals/projection,
not the default screen-authoring model.

For buttons with an explicit pixel-based appearance, build a
[`gts::ui::UiButtonWidget`](engine/modules/rendering/core/ui/UiWidget.h)
with empty `styleClass` and `labelStyleClass`. Call
`sync(context, text, state, style)` each update and forward events through
`onEvent`. Supply `UiButtonState` for visibility, enabled state and active
choice, and `UiButtonStyle` for colors, border widths and corner radius.
The widget resolves hover, press and keyboard focus on its own surface.
A hidden button retains its requested enabled state. It cannot receive focus
or input until both visible and enabled. Calling `setVisible` and `setEnabled`
in either order gives the same interaction state.
Active choices keep their highlight when disabled. Tabs, list items and
menu items also publish the active choice as selected for accessibility.
Use `setSelected(context, selected)` to report selection independently
of appearance, including on buttons styled through `UiTheme`.

Set `UiButtonDesc::circular` to center a circular face inside the button's
layout. The shorter side in surface pixels sets the diameter. Only the disk
accepts pointer hits. A solid fill and the pixel border follow the same
circle, including the keyboard focus border. Corner radius applies to
rectangular buttons. Child content still uses the layout rectangle. Inset
transparent icons to fit the face. The button does not mask child images.

Use `gts::ui::UiRadialProgressWidget` from
[`UiWidget.h`](engine/modules/rendering/core/ui/UiWidget.h) for a passive
progress ring. Call `build(context, parent, desc)` with a
`gts::ui::UiRadialProgressDesc`. Set `layout`, `widthPixels`, `trackColor`,
`fillColor` and `accessibilityName`. The ring fits the shorter side and
extends inward. The fill starts at twelve o'clock and advances clockwise
unless `clockwise` is false. Both the initial `value` and subsequent
`setValue(context, fraction)` clamp to the range 0–1. Zero shows only the
track. One shows a full ring. Use `setVisible` and `destroy` as for other
retained widgets.

For custom visuals, `UiCircleData::fitInside` uses that same disk geometry.
Its default is false and fills the bounds as an ellipse. Hit testing follows
the rendered ellipse. The optional `stroke` uses `UiCircleStroke` with
`widthPixels`, `color`, `trackColor`, `fraction` and `clockwise`.
A zero width omits the stroke.

For a boolean choice, use [`gts::ui::UiCheckboxWidget`](engine/modules/rendering/core/ui/UiCheckboxWidget.h).
Call `build(context, parent, buttonDesc, checked)`. The box and its label
share a single focus target. Forward events through `onEvent` and toggle
the owning value once when `consumePressed()` returns true. Call
`setChecked(context, checked)` after styling each update to synchronize
the SVG, label spacing and accessible checked state.

UI rectangles and pointer positions use normalized surface coordinates.
The runtime owns the default surface's viewport, bounds and visibility. Mount
scene UI there and use `gts::ui::fillLayout()` to cover the displayed scene.
The editor uses a separate window surface above the scene. The renderer clips
each surface to its framebuffer rectangle, including floating widgets and shadows.
With `UiSurfaceDesc::passThroughEmpty`, points without a widget hit can reach a
lower surface unless the upper surface has a modal. Pointer capture stays with
its surface across edges. `UiSystem` calls `UiInputDispatcher::leaveSurface`
to send pointer-leave events on a crossing and clear focus on a press elsewhere.
Keyboard and pointer routing are independent. If a click and navigation arrive
together, the current keyboard owner receives the keys before focus moves.
`UiDispatchResult::surface` identifies the pointer surface and `keyboardSurface`
identifies the keyboard owner. Inspect each event's surface before using its
handles. Keyboard consumption and cancellation reflect the keyboard dispatch.
Set `UiInputFrame::pointerPresent` to false for a keyboard-only frame.

The window UI is composed at output resolution after the 3D scene. Desktop
scaling is reflected in the framebuffer size and in the conversion from window
coordinates to framebuffer pixels. Normalized layouts need no additional DPI
multiplier. Pixel lengths refer to framebuffer pixels, independent of the
internal 3D resolution.

Read `context.document.surfaceMetrics()` in a composition or widget. The
document owns this `UiSurfaceMetrics` value. Its `output()` covers the entire
framebuffer. `pixelWidth()`, `pixelHeight()` and `aspect()` describe the
surface's rounded pixel extent, with at least one pixel per axis.

- Use `normalizedWidth(px)` and `normalizedHeight(px)` for lengths or
  `unitsPerPixel()` for the two axis scales.
- `fromPixels(rect)` and `toPixels(rect)` convert between surface-local pixel
  rectangles and normalized local rectangles. Integer results round to the
  nearest pixel.
- `toLocal(point)` and `toScreen(point)` map normalized positions between the
  window and the surface. They preserve positions outside the rectangle for
  captured drags.
- `fromWindowPixels(rect)` and `toWindowPixels(rect)` convert between framebuffer
  pixels and normalized local rectangles, including the surface offset and size.

Use `UiLayoutUnit::Pixels` in preferred, minimum and maximum lengths for
fixed pixel dimensions. Horizontal and vertical lengths use the respective
pixel dimensions of the surface, including surfaces covering only part of
the window. For example, `layout.constraints.preferredHeight = {UiLayoutUnit::Pixels, 34.0f}`
requests a 34-pixel row within its available space.

Set `UiLayoutSpec::stackGapPixels` to a positive value for fixed spacing
between visible stack children. Otherwise the stack uses its normalized
`gap`. Set `UiRectData::usePixelMetrics` to interpret border thickness,
corner radius, shadow offset and blur in surface pixels, including values
from the theme. A pixel radius stays circular across aspect ratios. The
default for rectangles remains normalized units.

For a vertically scrolling list, give `UiScrollViewDesc::wheelStepPixels`
a positive step and build a vertical stack inside the view. Give the
viewport a bounded height, for example the remaining space in a dock.
The view uses the stack's measured height and clamps movement to its
extent. Fractional wheel steps are preserved. A visible `indicatorColor`
reserves a gutter and shows a passive position indicator on overflow.
The default step of zero keeps manual offsets and pointer routing unchanged.

Forward events to `UiScrollViewWidget::onEvent` before the child controls
and stop on `event.consumed`. Navigation brings the focused child into view.
If the wheel moves that child completely offscreen, the next submit reveals
it and consumes the event. Call `reveal(context, descendant)` to show an
initial selection. Layout keeps the target visible through resizing until
another target, a wheel gesture or `setContentOffset` takes over.

Use `UiFocusManager::requestTextInputFocus` to give a control keyboard
and text focus. The runtime supplies `UiInputFrame::keyboardEvents`.
The dispatcher sends the text owner ordered `KeyDown`, `KeyUp` and
`TextInput` events. Read `keyCode` as `GtsKey`, `modifiers` as
`ModifierFlags` and `textCodepoint` as a committed character. While editing,
direction keys and submit stay with the control. Tab moves focus, and
cancel reaches the field before the modal or window. Changing keyboard
focus ends text focus. `UiSystem::hasTextInputFocus()` checks the same
surface that owns keyboard dispatch. The runtime samples it before polling.
While editing, only UI cancel, forward and backward tab navigation, UI and
tool visibility, debug overlay visibility and screenshot actions receive
keyboard bindings. Application input gates still own gameplay restrictions
such as dialogue and inventory.

For live text editing, build a
[`gts::ui::UiTextFieldWidget`](engine/modules/rendering/core/ui/UiTextFieldWidget.h)
with a `UiButtonDesc`. Its `text` is the placeholder. Supply a font
and an accessible name. Call `sync(context, value)` during updates.
To focus a newly opened field and select its contents, call
`beginEditing(context)` after syncing its initial value and activating its focus scope.
Forward events through `onEvent`. When `consumeTextChanged()` returns
true, copy `text()` into the owning feature's state. The field keeps
its draft while editing and reads the model again after focus leaves.
In the default single-line mode, **Enter** ends editing. **Esc** restores the value from the start of
the edit and reports the change. The accessible value follows the draft.
The placeholder supplies a fallback name when no accessible name is given.
For explicit styling, call `applyStyle(context, style, invalid)` after
syncing a text or number field. `UiTextFieldStyle` supplies the background,
hover and editing fills, and focus and invalid borders. An invalid border
retains the focus width. Use `editing()` to observe whether the field is
accepting input.

Pass `gts::ui::UiTextFieldMode::Multiline` as the fourth argument to
`build` for a multiline field. **Enter** inserts a newline. **Up** and
**Down** move between visual lines, and the visible area follows the
caret. Wrapping leaves the original whitespace and explicit newlines in
`text()`. Click outside the field or press **Tab** to finish editing.

The bitmap layout supports printable ASCII input. Multiline fields also
accept line breaks and normalize pasted CRLF and CR to LF. A paste
containing unsupported characters, including line breaks in single-line
fields, leaves the selection untouched. **Shift** extends selection with
arrows, **Home** or **End**.
**Ctrl** or **Super** with **A**, **C**, **X** or **V** selects all,
copies, cuts or pastes. Adding **Alt** suppresses these shortcuts so
**AltGr** can produce text. These shortcuts also work in number fields.
Cut removes text only after a successful copy.

Windowed sessions use the system clipboard. A custom host may supply an
[`ITextClipboard`](engine/modules/rendering/core/windowing/output/ITextClipboard.h)
as the optional second argument to `UiSystem`. It must outlive the UI.
`textClipboard()` returns the borrowed pointer, null by default in
headless sessions. `readText()` returns an empty string when no text is
available. `writeText()` reports success.

`GlyphLayoutEngine::measureUiTextLine(font, text, scale, letterSpacing, caretOffsets)`
returns the width up to the first newline. Pass a `std::vector<float>*`
to collect the starting offset of zero and the offset after each byte
in the same pass. Omit the pointer for width alone.

For decimal values, build a [`gts::ui::UiNumberFieldWidget`](engine/modules/rendering/core/ui/UiNumberFieldWidget.h)
with a `UiButtonDesc` for font, layout and styling. Call
`sync(context, value, minimum, maximum)` during composition updates.
Forward events through `onEvent` and take the optional float from
`consumeCommittedValue()` in the same event handler. Apply it through
the owning feature. Use `editing()` and `invalid()` to style the draft.
The widget accepts finite decimal values within the inclusive bounds.
It treats comma and period as decimal separators. Text entry and caret
placement use the field's bound bitmap font.

For unsigned integers use the same field with
`syncUnsigned(context, value, minimum, maximum)` and
`consumeCommittedUnsigned()`. All three values are `uint32_t`. The field
parses digits directly and rejects signs, decimal separators, overflow
and values outside the inclusive bounds. Invalid text remains editable.

Build a [`gts::ui::UiSliderWidget`](engine/modules/rendering/core/ui/UiSliderWidget.h)
with a `UiSliderDesc` for layout, colours and an accessible name.
Call `sync(context, value, minimum, maximum, step)` with a positive step
and an increasing range. It returns the displayed float, so an adjacent
field can show the draft during a drag. Pass the committed model value
back to `sync` each frame. Forward events through `onEvent` and take
`consumeCommittedValue()` in the same handler. A track press steps from
the minimum. Dragging the thumb steps from the original value. By default,
release commits once, including outside the track. Cancel discards the draft.

Set `UiSliderDesc::liveUpdate` to `true` for live previews.
`consumeCommittedValue()` then reports the first drag sample, even if the
thumb hasn't moved, and each subsequent change. Release keeps the last
sample without reporting it twice. Cancel reports the value from the start
of the drag so the owner can restore it.

Focused `UiNavigationRole::Slider` nodes receive `UiEventType::NavigationAdjust`
for **Left/Right** by default. Set `UiNavigationNodeDesc::verticalAdjustment`
to use **Up/Down** instead. The widget commits one step per adjustment.
Use `gts::ui::stepValue(value, step, stepCount)` from the same header for
matching buttons. It applies a signed number of steps in decimal units,
preserving an off-grid starting value. The caller clamps the result.

Build a [`gts::ui::UiSplitterWidget`](engine/modules/rendering/core/ui/UiSplitterWidget.h)
for an interactive pane boundary. Pass a `UiSplitterDesc` with the pane's
dock edge, accessible name and default extent in pixels. Use Left or Right
for a width and Top or Bottom for a height. Fill is invalid. The parent
owns the pane sizes and positions the handle with
`sync(context, layout, visible, pixels, minimum, maximum)`. Forward events to
`onEvent` and apply `consumeChange()` results to the pane. Each reports the
clamped extent in pixels. The one-pixel divider expands to the full handle
on hover, keyboard focus or drag. The entire handle accepts pointer input
even when idle. Dragging uses pointer capture. Cancellation restores
the starting extent. Double-click restores the default. Arrow keys move the
focused divider eight pixels along its axis. Persist the size when `finished`
is true.

For an RGBA preview, build a [`gts::ui::UiColorSwatchWidget`](engine/modules/rendering/core/ui/UiColorSwatchWidget.h)
with `build(context, parent, layout)`. Give it approximately six times
as much width as height. Call `sync(context, color)` with a `UiColor`.
The left half shows opaque RGB. The right half shows the same colour
at the supplied alpha over a checkerboard. The swatch is passive and
can display a slider draft without committing it to the model.

Use [`gts::ui::UiIconWidget`](engine/modules/rendering/core/ui/UiIconWidget.h)
for a decorative engine icon. Call `build(context, parent, layout)`, then
`sync(context, "objects/folder", tint)` with a name relative to
[`resources/icons/`](resources/icons) without the extension. The widget
requests a cached clamped texture through the surface's resource provider.
Keep the accessible action name on the owning button. Author simple white
SVG shapes with a viewBox and explicit pixel dimensions at their display size.
Vulkan loads SVG textures at their intrinsic size with a 4096 pixel limit
per axis. Only the SVG decoder compiles the bundled NanoSVG headers.
The asset cooker uses the raster image decoder alone.

For a collapsible heading, build a [`gts::ui::UiDisclosureButtonWidget`](engine/modules/rendering/core/ui/UiDisclosureButtonWidget.h)
with a `UiButtonDesc`. Leave space at the right of the label for the
34-pixel chevron area. Forward events to `onEvent` and toggle the
owning view's expanded state when `consumePressed()` returns true.
Call `sync(context, expanded)` to update the chevron and accessibility
state. Use the same flag for `UiStackWidget::setVisible` on the rows.
For a popup, pass the open panel handle as the third argument to `sync`.
For a dedicated tree arrow, pass `gts::ui::UiDisclosureStyle::Tree` as
the fourth argument to `build`. This centers a right/down chevron.
Use `UiDisclosureStyle::BottomPane` for a centered chevron pointing up to
expand a bottom pane and down to collapse it.

Use [`gts::ui::UiContextMenuWidget`](engine/modules/rendering/core/ui/UiContextMenuWidget.h)
for commands on a target. Call `open(context, position, title, items, style)`
with normalized surface coordinates at the pointer or focused row, a
possibly empty title and ordered `UiContextMenuItem` values. Give each
action a unique unsigned ID and label. Set `enabled`, `separatorBefore`,
`icon` and `textColor` per item. The widget copies the items. Supply the
panel, row palette, font and text size in `UiContextMenuStyle`.
Use a full-surface composition root. Call `sync(context)` each update,
forward events while the menu is open and consume `consumeAction()` once
in the event handler. Escape and outside clicks dismiss without a choice.
Keep the target with the caller and call `destroy(context)` if it disappears.

For a single choice, build a [`gts::ui::UiDropdownWidget`](engine/modules/rendering/core/ui/UiDropdownWidget.h)
with a `UiDropdownDesc`. Set the button layout, font and accessible name.
Call `sync(context, options, value)` with a vector of `UiDropdownOption`
entries and the current unsigned value. Give each option a unique value
and a label. The button text is the fallback for an unmatched value.
Forward target events to `onEvent` and take `consumeSelection()` in the
same handler. It returns a value only when a different option is chosen.

The open menu uses the composition root as its overlay host. Use a
full-surface canvas root and forward events even when the target is
outside the trigger's pane. The list opens above or below the button,
widens to fit measured labels within the host, scrolls on overflow and
takes modal focus. **Up/Down** move focus and
**Enter** selects. **Esc** or an outside click closes without committing.
Call `destroy(context)` when removing the control, including when removing
its parent pane while the menu is open.

Set `fontSizePixels` on `UiLabelDesc`, `UiButtonDesc`, `UiTextData` or
`UiTypography` to size the font's grid cell height in output pixels. Actual
ink height depends on the atlas. A positive theme value overrides a local
pixel size. With neither set, text keeps its normalized scale. Line height
and letter spacing still use font metrics. Bind the font before layout.
`UiSystem::measureText` reports surface units and uses the arranged width
for word wrapping. Changing the bound font invalidates layout.

Grid font JSON accepts an optional `bearingX` in units of cell height.
It offsets the glyph image relative to the cursor without changing the
advance. For instance, `-0.125` compensates for two pixels of left padding
in a 16-pixel cell. The default is zero.

The runtime sets the output size before scene loading and input dispatch.
Custom hosts call `UiSystem::setOutputSize(width, height)` with framebuffer
dimensions before composing UI and whenever the output changes. This updates
all surfaces, including those with input disabled. Supplying dimensions to
`dispatchInput` or command extraction updates the same metrics. Omitting
dimensions during dispatch reuses the last output size. For a standalone
document use `document.setSurfaceMetrics(UiSurfaceMetrics(width, height))`
before `updateLayout`. Pixel sizing does not apply OS display scaling.
Direct callers can supply a final `measureWrapped` callback to
`UiDocument::updateLayout` to remeasure content-height text at its arranged
width. Scrolling uses the final measured height. `UiSystem` supplies both
measurement callbacks automatically.

[UiGridGeometry](engine/modules/ui/UiGridGeometry.h) takes a snapshot of a
resolved grid node. `cellAt(x, y)` takes surface-local pointer coordinates and
returns a zero-based column and row, excluding gaps and clipped areas.
`slot(column, row, columnSpan, rowSpan)` gives the same unclipped rectangle
used by layout for a valid span. Recreate the snapshot after layout changes.

`UiDropTargetDesc::canDrop` optionally validates the target node, typed payload
and surface-local pointer coordinates. Keep it side-effect free. Its captures
must remain valid until target removal. Type-compatible targets still receive
hover events. Query `UiDragDropManager::canDrop(targetNode)` again after changing
the payload. Release revalidates before emitting a drop. Rejection leaves the
source responsible for clearing its preview. Use `UiSystem::floatingRoot(surface)`
as the parent for floating visuals. The surface owns this input-disabled layer
above ordinary UI. The widget owns its children and removes them on destruction.
For controls that drag without transferring a payload, set
`UiDragSourceDesc::allowDrop` to `false`. This retains pointer capture
and drag events, skips drop targets and suppresses wheel events during
the drag. Ordinary drag sources allow drops by default.
Hiding a surface ends its active drag and releases pointer capture. Mounted
sources and targets stay registered. `UiDragDropManager::clearContext` releases
the current drag, while `clear()` also removes the registrations.

Set `UiStateFlags::suppressVisuals` on a drag source to skip drawing its entire
subtree while retaining layout, input, focus and drag ownership. Clear the flag
when dragging ends, including cancellation.

For a passive tooltip, build one panel under the floating root and assign its
handle to each owner through `UiButtonDesc::tooltip` or the semantic descriptor’s
`relationships.tooltip`. Call `UiSystem::syncTooltip(surface, panel, size, delaySeconds)`
each update, including when hiding the owners. It returns the owner to describe
after pointer hover or navigation focus. The default delay is 0.2 seconds,
advanced by `UiSystem::updateAnimations(dt)`. With no eligible owner the call
hides the panel and returns `UI_INVALID_HANDLE`. Pressing or dragging dismisses
the tooltip. Size is in surface units. Placement flips at the pointer or focus
bounds and stays inside the surface. The caller supplies content and destroys
the panel with its widget.

Set `fitInside` on `UiImageDesc` or `UiImageData` with the original width-to-height
`imageAspect` and clockwise `rotation` in radians to fit the rotated image to
its bounds in pixels. The default keeps the original stretch behavior.

Cancel first releases an armed or active drag without clicking or dismissing
the modal. Otherwise the top modal receives cancel. Both consume the action.
When `engine.close` and `engine.ui_cancel` coincide, the runtime honors
`UiDispatchResult::cancelConsumed` before closing the application.

Renderer-side compositions, widgets, panel-skin bridges, draw buffers and glyph
layout use paired `.h`/`.cpp` implementations in `gravitas_rendering`. Include
`UiSystem.h` directly when calling system operations; `UiWidget.h` forward-declares
the system. System implementation files separate surface/node ownership, input,
composition/assets, services and rendering. Visual resolution, clipping helpers
and JSON helpers are private renderer details; `UiRenderResolver.h` is no longer
a consumer header. Localization lookup candidates are private runtime state.

`UiSystem` borrows its optional resource provider for its own lifetime. Bound font
pointers must outlive their retained nodes, and a tracked asset consumer's optional
binding resolver must outlive that consumer. `clear()` releases compositions,
surfaces and consumers while retaining registered widget assets, packages and
localization catalogs. Reloads preserve existing validation, dependency and
consumer-rebuild order; localization preserves namespace and locale fallback
precedence. Serialized UI and widget-asset saves also report close failures.
Package references for serialized trees, widgets and localization must match
their payload IDs. Registration rejects mismatches before changing providers.
Failed asset reloads retain the previous effective provider when available.

`UiSystem::instantiateUiAsset` tracks a registered tree by ID when given its
definition or an equivalent serialized value. Anonymous trees and distinct
inline trees keep their own definition, even when an ID is later registered.
Reloads resolve the current registered tree before replacing the mount.
An unavailable source reports a consumer failure and keeps the existing mount.

`gravitas_ui` owns the compiled CPU document, surface and interaction services.
Ordinary value operations, context access and default input installation are also
compiled; use `input/UiDefaultBindings.h` in place of the removed `.hpp` include.
Observable templates and defaulted value comparisons remain header definitions.
Document tree storage, layout and visual generation have separate implementation
files. Shared node queries and animation/binding property setters are private.
Use document setters to preserve dirty/revision tracking when changing authored
layout, style, state or payload. Node pointers and getter references borrow their
owning document, manager or surface; do not retain them across removal or clear.

`UiSurface::updateAccessibility()` compares the surface's semantic state
and queues announcements in document order. Input dispatch and binding
updates use this operation. Unchanged document and semantic inputs reuse
the previous snapshot and report the current number of queued announcements.
A standalone manager's `update(document)` always evaluates the supplied document.
`UiSemanticDesc` and `UiSemanticRelationship` compare by value. Assigning
an equal descriptor preserves the snapshot.

Animation and binding runtime records are private; their former `find(id)` record
accessors are removed. Retain the returned IDs for cancellation/unbinding and use
`isAnimating`, `activeCount` or `bindingsForTarget` for supported observations.
Binding sources that capture an observable by reference require it to outlive the
binding; the shared-pointer overload captures a weak pointer and expires with its
source. Theme parents remain owned copies, including during theme copy/assignment.

Input dispatch preserves pointer, drag, navigation, cancel and focus event order.
A repeated nonzero frame ID returns the previous dispatch without emitting again;
zero requests a fresh dispatch. Shared node-availability checks include hidden/
disabled ancestors; modal-layer, scope and group policies apply separately.
When a primary pointer press takes focus, it clears the primary device's
previous navigation target. Subsequent navigation and submit use the
clicked control if it participates in navigation. Other devices keep
their own targets. Directional navigation retains its scoring, wrapping
and tie order. Disabled dispatch clears interaction state.
Binding and animation updates retain sorted-ID
processing and remove finished animations before calling completion callbacks.
UI frame services remain optional current-call borrows.

UI handlers translate semantic application events/requests into frontend state;
domain systems do not mutate concrete retained state. For an immediate
handoff to an external interaction, the application reports acceptance in the
same call and keeps session identity. Set the singleton
`gts::vn::InteractionFrontendSessionComponent` active to use the interaction
slot. Supply `speakerName` and `feedbackText` or leave feedback empty for a
stage alone. A custom `VNExternalPresentationComponent` is optional. Clear
the components you supplied when the interaction closes.

[IUiResourceProvider](engine/modules/rendering/contracts/ui-resources/IUiResourceProvider.h)
offers texture/clamped/pixel requests, dimensions and font acquisition/metadata.
It cannot allocate camera buffers/object slots or upload meshes. UI contexts and
`RenderingControllerContext::uiResources` supply this narrow non-owning borrow.
Returned resources follow the provider cache lifetime; no new lifetime is created
by requesting a handle. Include asset color-space values explicitly when selecting
them. Broad `IResourceProvider` allocation is an engine integration/backend concern.

Compositions can borrow scene fonts/grids/VN runtimes. Gravitas destroys retained
borrowers before scene data during runtime unload. If hosting UI independently,
provide the same ordering yourself. Do not keep callback/service/component pointers
after the owning mount, scene or current frame expires.

### Dialogue graph files

[`gts::dialogue::DialogueGraphDocument`](engine/modules/narrative/dialogue/runtime/DialogueGraphDocument.h)
in `gravitas_dialogue` owns one `DialogueGraph` and an optional layout represented
by the `positions` map. Pass only `graph` to the registry or runtime. File
operations require neither a world nor a VN frontend and never run callbacks.

```cpp
auto document = gts::dialogue::DialogueGraphDocument::load(path);
document.positions[document.graph.startNode] = {40.0f, 80.0f};
document.save(path);
registry.addGraph(document.graph);
```

Version 2 keeps the asset UUID separate from the gameplay graph key.

```json
{
  "version": 2,
  "assetId": "5f543367-7248-4f83-a8b9-cdb859dff111",
  "id": "crossing",
  "startNode": "ask",
  "nodes": [
    {
      "id": "ask",
      "speaker": "Guide",
      "text": "Ready to cross?",
      "choices": [
        {
          "text": "Lead the way.",
          "targetNode": "go",
          "conditions": [{ "id": "has_pass", "args": { "route": "east" } }]
        },
        { "text": "Later." }
      ]
    },
    { "id": "go", "onEnterActions": [{ "id": "cross" }], "end": true }
  ],
  "editor": { "positions": { "ask": [40, 80], "go": [400, 80] } }
}
```

- Supply a nonblank graph `id`, a `startNode` and a nonempty `nodes` array.
  Node IDs must be unique and nonblank. All nonempty links must resolve
  inside the graph. Forward links and loops are valid.
- Nodes can supply `speaker`, `text`, `nextNode`, `choices`, `onEnterActions`,
  `onExitActions` and `end`. Omitted strings and lists are empty. When no
  choices are visible, advancing follows `nextNode` or ends if it is empty.
  An immediate end (`end: true`) runs entry and exit actions without waiting
  for input and cannot have choices or a nonempty `nextNode`. The default
  is `false`.
- Each choice requires nonblank `text` and can supply `conditions`, `actions`
  and `targetNode`. A missing or empty target ends dialogue after the choice
  actions. Each condition or action has a nonblank `id` and optional `args`
  mapping nonblank names to strings. Applications own handler IDs and
  argument semantics. See [playback order](#headless-dialogue-versus-vn).
- Optional `editor.positions` maps any subset of node IDs to finite
  `[x, y]` canvas coordinates (`glm::vec2`). Layout has no effect on playback.

`save` requires each node's map key to match its ID. It sorts nodes, arguments
and positions by key while preserving choice, condition and action order.
It checks the result with the same reader as `load` before using
[`GtsJsonParser::replaceFile`](#json-assets-and-cooking) in an existing directory.
Invalid documents, unknown fields and unsupported versions throw
`std::invalid_argument`. File and replacement errors propagate to the caller.

The default `DialogueReadMode::Playback` checks links and choice text.
Use `DialogueGraphDocument::load(path, DialogueReadMode::Editing)` to
repair unknown start, continuation or choice targets and blank choice
text. All other schema checks still apply. `DialogueGraph::linkIssues()`
returns a list of `DialogueIssue` values with `nodeId`, `message` and
`warning`. An empty node ID identifies a graph-wide issue. Saving always
uses the playback checks.

`DialogueNode::remapTargets(ids)` rewrites nonempty continuation and choice
targets from a map of old to new IDs. Map a destination to the empty string
to disconnect it. Unlisted targets remain intact unless the caller passes
`DialogueNode::ExternalLinks::Disconnect`. The caller owns node IDs, the
graph start, action arguments, editor layout and presentation cues.

`DialogueGraph::topology()` reports `unreachable` node IDs and `loops`
as pairs of source ID and output index. Choice indices start at zero,
and the continuation index equals the choice count. The traversal
includes disconnected components when finding loops. It assumes each
conditional choice can pass or fail without running game code.
`DialogueNode::canContinue()` identifies nodes that can reach the
continuation or end by advancing when no choice is visible.

### Headless dialogue versus VN

`gts::dialogue::DialogueGraph` owns nodes, choices, condition/action identifiers
and argument maps. `DialogueRuntime` owns its active graph/registries and supports
`start`, `advance`, `selectChoice(visibleIndex)`, `refreshVisibleChoices`, `end`
and `isActive`. Check operation booleans/status. Conditions/actions are application
callbacks; the engine does not define quest, affinity or save schemas. Default
unknown actions are ignored and missing nodes end dialogue; configure
`DialogueRuntimeConfig` deliberately when changing those policies.
Graph, node, choice, action and condition equality compares all playback
fields, including list order and argument values. A graph comparison
excludes the document's editor positions.

`DialogueRuntimeComponent`, graph/start-request components, `DialogueSystem` and
semantic dialogue events provide ECS integration. Callback contexts borrow the
current world only for their call. Headless dialogue links core without rendering.

`gravitas_dialogue` is compiled. Include `DialogueSystem.h` in place of the removed
`.hpp`; it remains the controller-system entry point. Register graphs through
`DialogueGraphRegistryComponent::addGraph` by value. Passing `std::move(graph)`
transfers an owned graph after validation. The registry replaces an existing
entry for the same nonempty ID. Request starts through
`DialogueStartRequestComponent::requestGraphId` or `requestGraph`. Registry storage
and pending-request fields are private. The system consumes a pending request once,
including an unknown graph ID; an unresolved ID leaves the current runtime alone.
Use `tryRequestGraphId(id)` to preserve an earlier pending request. It returns
false if a graph or ID is already queued. A successful request still resolves
the ID at consumption time. Check the active runtime separately.

`DialogueSystem::startRequestedDialogue(ctx)` lets a controller process one pending
start against the world's existing `DialogueRuntimeComponent` after the regular
dialogue update. It leaves the request pending if the runtime is absent. The
system takes the request before running entry actions, so a request made by an
entry action remains available for the next call. State events still publish
during `DialogueSystem::update`.

`start` copies or moves the supplied graph and replaces the previous graph without
running its exit actions. Choice filtering preserves authored order, short-circuits
on the first false/unknown condition and accepts choices with no conditions.
`selectChoice` uses the last visible list and rechecks conditions before selecting.
It returns false without running actions if the row disappeared or now refers to
another authored choice. Present the refreshed list before accepting a new click.
Only submit input for the displayed node revision.
`advance` refuses while a visible choice exists. Choice actions precede current-node
exit actions and target-node entry actions. Each node exit runs its actions
once, including an empty-target choice or a missing target that ends dialogue.
With `endOnMissingNode` disabled, a missing target leaves the current node
active without running its exit actions. Each action
notifies `actionRequested` before looking up/executing its registered handler.

Graph/node/choice getters borrow runtime data; do not retain views across operations
that replace or refresh it. Context variables and IDs are owned values; world/frame
services are optional borrows and are never retained by the runtime. State events
remain controller-update observations: start, then revised node/choices, then end.
Choice refresh alone does not increment the revision. A different visible list
publishes a choices event without repeating the node event. Replacing a graph while
already active does not publish another start event; the eventual end event retains
the graph ID observed at the last inactive-to-active transition.

`gts::vn` adds `VNRuntime`, stage/script timing, typewriter and retained frontend
adaptation. `VNSystem` owns runtime integration; `VNPresentationProfile` and
frontend/playback/external-presentation/session components belong to UI/integration.
The VN adapter presents dialogue choices and returns decisions to dialogue; it
does not merge the two runtimes or own application business state. Use the semantic
slots in `VNPresentationProfile::interactionLayout` for every profile.
Supply `VNExecutionInputs`/runtime profiles from composition so modal entry and
return restore the intended simulation/controller participation.

VN stage operations, script/value helpers and command registration are compiled in
`gravitas_vn_runtime` with neighboring `.h`/`.cpp` files. Runtime and stage getters
borrow their owner; `findSprite` and `findPreset` return optional borrows. Do not
retain sprite views across stage clear/removal, or runtime data across reset/start.
`spritesForRender` returns an owned snapshot sorted by z-order, then sprite ID.
Command handlers borrow the runtime, stage and frame only during their call; they
must not retain frame services. Missing custom handlers complete without an action.

Playback updates stage tweens, then typewriter text, then the current wait state,
then commands while running. Continue first reveals unfinished text; a later press
resumes command processing. Each update executes at most 512 commands before
waiting for `resumeExternalCommand`. Animation waits cover all active stage tweens.
Both script-start overloads share the same reset path; starting preserves the stage,
while `stop` clears it. These existing playback rules remain unchanged.

The full system prioritizes active dialogue, then an accepted interaction session,
then standalone script playback. Only the displayed dialogue revision accepts
input, and input pauses during fades. When a choice or advance ends a graph, `VNSystem` processes
one requested successor before deciding whether to restore gameplay. A successful
handoff presents the successor in the same frame without applying the triggering
input twice. Synchronous dialogue callbacks can also hand off to an interaction
session in the same update. The interaction screen alone uses
`VNExternalPresentationComponent`. Its revisions and one-shot animation
requests control the interaction stage.
Execution-profile restoration retains stack ownership: a failed pop leaves the
system's profile marked as pushed so it can retry.

### Dialogue presentation files

[DialoguePresentation.h](engine/modules/narrative/visualnovel/systems/DialoguePresentation.h)
belongs to `gravitas_visualnovel`. Load the graph first. Use
`gts::vn::DialoguePresentation::load(path, graph)` and insert the result in
the scene's `DialoguePresentationsComponent::graphs` under `graph.id`.
Resolve background and portrait UUIDs into the transient `imagePaths` map
before playback. The application chooses the path. Unregistered graphs use World when
presented by `VNSystem`. Headless `DialogueRuntime` needs no presentation.

```json
{
  "version": 2,
  "assetId": "cacfac63-28c0-4908-be5a-d8d7ed29a7fe",
  "graph": "5f543367-7248-4f83-a8b9-cdb859dff111",
  "mode": "world",
  "stages": [
    { "background": "8a474db2-780a-4692-bed9-94b48a3ae86b", "portraits": [
      { "image": "40f665c5-53b2-48c7-8bee-075b4abcf539", "x": 0.65, "y": 0.5, "width": 0.35, "height": 0.9 }
    ] }
  ],
  "nodes": {
    "remember": { "mode": "vn", "fade": 0.6, "appear": 0.3 },
    "return": { "fade": 0.6 }
  }
}
```

- `world` presents text and choices over the scene. `vn` uses a full-screen
  stage. `ambient` shows timed speech over the scene without blocking gameplay.
  `ambientConflict(graph)` explains any choices, overrides or fades that
  prevent selecting Ambient. Ambient is a conversation-wide mode.
- Each entry in `nodes` targets a stable node ID. Omitted modes resolve
  directly to the conversation mode. `stage` indexes the complete stage
  in `stages`, starting at zero. Stage zero is the default. An empty
  background selects black. Portraits draw in array order with normalized
  centers in [0, 1] and sizes in [0.01, 2].
- `fade` is the total duration through black. The scene changes halfway.
  `portrait` selects the zero-based target for `appear` and `shake`.
  Durations default to zero and range up to 10 seconds. Shake uses
  normalized `amplitude` (default 0.006, range 0–0.2) and `frequency`
  (default 24 Hz, range 1–60). Entry cues run once per visit.
- `save(path, graph)` and `load` check the same schema, graph ID, node IDs
  and stage and animation references. Invalid data raises
  `std::invalid_argument`. Use `validate(graph)` to check references and
  mode constraints in an edited presentation. Ambient speech advances
  automatically, so a cycle anywhere in an Ambient graph is an error.
  Pass `gts::dialogue::DialogueReadMode::Editing` as the last argument
  to `load` or `validate` to defer that cycle check while repairing links.
  World and visual novel conversations allow interactive loops.

[DialoguePlayback](engine/modules/narrative/visualnovel/systems/DialoguePlayback.h)
is the shared presentation adapter. Use one per playback session. Call
`update` with the target VN runtime, the active dialogue runtime, its
presentation and elapsed seconds. It stages the current node and calls
`VNRuntime::updatePresentation` to advance tweens and text. The caller
owns traversal. `decide(dialogue, visibleChoice, continuePressed)` returns
`DialoguePlayback::Step::Wait`, `Advance` or `Choose`. Pass a negative index
for no choice. A valid visible choice takes priority. A continue or timed
advance requires an empty choice list. `acceptsInput` and `autoAdvance`
expose the underlying manual and ambient timing gates.
`snapshot` adds the current fade and ambient state to the owned
`VNRuntime::presentationState()` result.

### VN continuation prompt

`gravitas_visualnovel` is the compiled feature entry point. Link it directly for VN
integration, or obtain it through `GravitasEngine`. Its runtime and UI frontend
have separate targets:

```mermaid
flowchart LR
    Game[Application] --> VN[gravitas_visualnovel<br/>VNSystem]
    VN --> Runtime[gravitas_vn_runtime<br/>script, stage, timing]
    VN --> Frontend[gravitas_vn_frontend<br/>private UI composition]
    Frontend --> UI[Public UI / rendering API]
    Runtime --> Core[gravitas_core]
    VN --> Dialogue[gravitas_dialogue]
    VN --> Execution[VN execution contracts]
```

`gravitas_vn_runtime` is available with rendering disabled and links only core.
It owns `VNRuntime` playback and exposes UI-free values, including
[VNPresentationState](engine/modules/narrative/visualnovel/runtime/VNPresentationState.h).
`VNSystem` coordinates runtime updates, input, execution selections and public
render-pass visibility policy. It sends an owned snapshot of background, sprites,
dialogue and continuation state to its privately owned frontend. The frontend
returns a selected-choice index; it does not advance playback or inspect a runtime.
The system retains no widget, mount or composition identities.

`gravitas_vn_frontend` uses the supported UI/rendering API and exists only with
rendering enabled. Public skin/layout values in VN configuration are intentional
dependencies on UI authoring contracts. Its widgets, UI building helpers,
`VNDialogueUi` and `VNFrontend` live under a private include directory;
applications must not include those implementation headers. No abstract renderer
or backend registry is required for this composition. `gravitas_dialogue` remains
independent of both VN and rendering. Include
[VNSystem.h](engine/modules/narrative/visualnovel/systems/VNSystem.h) for system
configuration and integration.

`VNSystemConfig::runtime.continueAction` names the action to advance dialogue
(default `engine.ui_primary`). The application registers its bindings and supplies
the execution selections when adding `VNSystem` to the world's controller systems.
The system resolves the action's first registered trigger from the live
`InputBindingRegistry`, using `formatInputTrigger`. Rebinding is reflected on the
next VN update. The label describes that registered binding, not a guarantee of
context routing or device availability; no automatic device selection is provided.
An absent input service, empty action or missing binding uses the unbound caption,
never a fabricated default key.

| Configuration | Contract |
| --- | --- |
| `VNSystemConfig::ui.showContinuePrompt` | Enables the passive prompt; defaults to `true` |
| `ui.continueCaption` | Text following the binding; defaults to `Continue`; empty shows only the binding |
| `ui.unboundCaption` | Missing-binding text; defaults to `UNBOUND` |
| `ui.profile.interactionLayout.continuePromptSlot` | Semantic placement/sizing relative to the dialogue area |
| `ui.profile.dialogueSkin.continuePrompt` | Independent panel skin, including its content padding |
| `ui.profile.dialogueSkin.continueIndicator` | Prompt text color |
| `ui.profile.dialogueSkin.continueTextScale` | Prompt text scale, default `0.018f` |

The prompt panel is a sibling of the dialogue panel in the VN dialogue layer. Its
label is inside its own padded content container, outside the dialogue body's
layout. It has no click handler, pointer capture or navigation entry. Existing
choice buttons retain their interactions. A content-sized slot grows with the
binding and caption; margins use normalized surface coordinates, so a negative
bottom margin places the prompt below the dialogue area's edge. Leave enough
screen space below the dialogue for that placement.

`bodyTextSlot` and `speakerTextSlot` insets are fractions of the padded
content area of the dialogue panel and nameplate respectively.
When a profile supplies `dialogueSkin.choice.hover`, the VN theme uses it
for both pointer hover and keyboard focus on choices. Host styles can inherit
`gts::vn::VNThemeClass::ChoiceButton` on the same surface.

For example, during scene setup after preparing execution inputs and a font:

```cpp
gts::vn::VNSystemConfig config;
config.runtime.continueAction = "example.interact";
config.ui.font = dialogueFont; // Borrowed; must outlive the mounted UI.
config.ui.profile.interactionLayout.continuePromptSlot = gts::vn::vnOverlaySlot(
    {UiLayoutUnit::Content, 0.0f},
    {UiLayoutUnit::Content, 0.0f},
    UiLayoutAlignment::End,
    UiLayoutAlignment::End,
    UiThickness{0.0f, 0.0f, 0.0f, -0.044f});
world.addControllerSystem<gts::vn::VNSystem>(vnGroup, executionInputs, std::move(config));
```

The system shows the prompt only for advanceable dialogue after its text has
finished revealing. Choices, automatic waits, inactive dialogue and interaction
feedback without progression hide it. This does not change the existing
progression or typewriter input behavior. In particular, click-anywhere advancement
is not implemented by this prompt.

`VNPresentationState::continuePrompt` contains `available` and an owned
`bindingLabel` (empty uses `unboundCaption`). The default state hides the prompt.
The frontend additionally checks dialogue visibility, text completion and absence
of choices. Its mounted composition owns the snapshot. Destroy retained UI before its owning scene
systems, as the engine's normal scene teardown does. The former `VNDialogueUi`
direct-building helpers are now private implementation, not a consumer API.
The private `VNDialogueUi` composition owns its widgets and choice-event handling;
there is no separate forwarding composition or default-surface builder.

[VNDialogueView](engine/modules/narrative/visualnovel/ui/VNDialogueView.h)
mounts the same retained view on a supplied surface for scene and editor use.
`mount` returns the composition ID. `present` takes an owned snapshot and
`consumeChoice` returns the selected index or -1. The UI system owns the
composition. Use the same UI system for all three calls and keep the configured
font alive until the composition is destroyed.

For game-owned UI embedded in VN, `VNFrontendStateComponent` remains the explicit
UI extension contract. It publishes the current interaction/modal slot identities
for UI coordinators to mount their content; they are valid only in that live UI
document. Gameplay and `gravitas_vn_runtime` do not inspect those handles. This
extension contract deliberately depends on UI and must not be used by a UI-free
playback host. Applications normally install `VNSystem`; linking the frontend
alone does not install a system or display a VN interface.

## Typed requests and observed results

[GtsCommandBuffer](engine/core/command/GtsCommandBuffer.h) is a movable,
noncopyable enqueue-only transport on the engine thread. Core owns storage;
consumption is private. A frame's producer pointer is a current-call borrow.

| Producer operation | Meaning |
| --- | --- |
| `requestChangeScene(name, unique_ptr<GtsSceneTransitionData>)` | Integration moves a destination and optional owned envelope into deferred navigation |
| `requestTogglePause()` | Toggle simulation pause while controllers continue |
| `requestQuit()` | Request coordinated shutdown |
| `requestExtensionCommand(name, std::any)` | Generic transport for capability-owned typed helpers; not permission to invent private command names |
| `gts::rendering::requestScreenshot(commands, directory)` | Typed renderer capture request |
| `requestApplyGraphicsSettings(commands, settings)` | Typed settings request returning owned observation |
| `requestSetFrustumCullingEnabled`, `requestSetFrustumFreeze` | Typed culling controls |

Application integration translates its domain navigation into an engine envelope
derived from `GtsSceneTransitionData`; ordinary persistent values need not inherit
engine transport. The command owns that envelope through destination `onLoad`;
copy/apply its values before returning. An envelope containing raw pointers does
not own their targets. Payload allocation/copy errors propagate normally.

FIFO requests, including repeated names/multiple switches, are retained. Rendering
extensions drain before rendering; remaining lifecycle/pause/quit commands drain
afterward. Writes during detached dispatch wait for a later batch. Unknown scene
IDs reject before unload; unknown extension names have no application guarantee.
Screenshot plus quit can capture the final frame, and shutdown drains pending
image writes. Quit marks loop termination without discarding later FIFO entries
in that already-detached batch.

Rendering requests expose the typed producer functions only. Command names,
transport payloads and completion writers are engine-private; consumers must not
construct extension payloads directly. Screenshot directory ownership and FIFO
ordering remain unchanged. The compiled `gravitas_rendering_controller_contracts`
target supplies both `controllerContext` overloads; returned contexts and their
optional resource services borrow the current frame and must not be retained.

### Graphics receipts and persistence

[GraphicsSettingsRequest.h](engine/modules/rendering/contracts/commands/GraphicsSettingsRequest.h)
defines `GraphicsSettingsRequest`, a `shared_ptr<const GraphicsSettingsRequestResult>`.
Submit with `requestApplyGraphicsSettings(commands, preferences)`, then inspect
the retained receipt on later controller frames. It owns `requested`, `message`,
`status` and optional `observed` runtime values; it borrows no window/world/backend.
Shared ownership does not make concurrent reads/writes safe: observe on the engine
thread. Dropping your receipt does not cancel application.

| Status | Interpretation |
| --- | --- |
| `Queued` | Transport owns the request; application not attempted |
| `Pending` | Accepted, with deferred output/resource work |
| `Applied` | Application completed; inspect observed values for effective fallbacks |
| `Rejected` | Invalid/unsupported request or unavailable application service; inspect message |
| `Superseded` | A newer accepted settings/culling request replaced unfinished work |
| `Abandoned` | Writer/renderer released unfinished work before completion |

Receipts can survive scene changes and shutdown. Terminal results remain
historical; rejected requests do not replace earlier accepted settings or a pending
receipt. Only engine-private completion publishes status. Headless mode has no
effective window/presentation mode; monitor/present-mode fallback can differ from
accepted requested preferences. `observed` is a published snapshot, not a live query.

Saving preferences is application persistence, independent of application outcome.
A file write can fail while a live request applies, and a saved request can be
rejected by the backend. Report both facts. No generic user-confirmation, rollback,
atomic filesystem replacement or save-format policy is implied by this API.

## JSON, assets and cooking

Models can come directly from Blender's native glTF 2.0/GLB exporter. Select the
intended meshes, pivots, optional armature and named clips. Animate local
translation, rotation and scale on nodes, including meshless parents. Export
related channels as one named clip. Request the GLB with `requestGtsModel`. The
importer keeps parent order and maps animation nodes to the selected model scene.
Ordinary props require no skin. Independent rigs remain separate. Targets outside
the selected scene, ambiguous shared targets and tracks spanning independent
rigs are unsupported. Keep the editable `.blend` and stable clip names.

Export shape keys as dense `VEC3 FLOAT` deltas for `POSITION` and/or `NORMAL`.
Sparse accessors and other target attributes are unsupported. The importer
resolves each node's weights from its override, the mesh defaults or zero
when both are absent. A mesh with morph targets gets a pose even without
animation clips. A glTF `weights` channel uses tightly packed `SCALAR FLOAT`
output with the key layout described under [Models, instances and animation](#models-instances-and-animation).

[GtsJsonParser](engine/core/json/GtsJsonParser.h) reads and writes owned
[GtsJsonValue](engine/core/json/GtsJsonValue.h) trees. Use `parse(source, output,
error)` and `serialize(value, indent)` for text. A failed parse returns false and
leaves the output unchanged. Use `loadFile(path)` and `saveFile(path, value)`
for files. Saving serializes before opening the file, then overwrites it with
compact JSON and a trailing newline. File operations throw `GtsJsonFileError`
with the path in the message and the failed `operation` (open, read, write or
close). Invalid JSON on load or an unserializable value throws
`std::invalid_argument`. Use `replaceFile(path, value)` to write a sibling
`.tmp` file and rename it over the destination only after a successful close.
An existing temporary path causes an error. Callers own directory creation,
schema versions and domain validation.

Use `try*` and `find*` for tolerant lookups. Strict object reads throw
`std::invalid_argument` naming the field for a missing required key, wrong type
(including null) or failed constraint. `requireObject`, `requireArray`,
`requireString` and `requireNonBlankString` borrow from the document. Arrays allow
zero elements by default. `requireNonBlankString` rejects empty strings and strings
containing only spaces, tabs or line breaks. `requireInt32`, `requireFloat`
and `requireBool` return values. `int32Or`, `floatOr`, `boolOr` and `objectOrEmpty` use a default
only when the key is absent. Numeric reads accept inclusive `GtsJsonRange<T>`
bounds that also apply to a default when used.

`requireVec3(key)` reads exactly three finite floats. Constructing a JSON value
from a `glm::vec3` writes the same XYZ array. `requireOnlyKeys({"x", "y"})`
rejects unknown object members. Use the typed reads to require individual keys.
`set(key, value)` replaces an object member in place or appends a new one.
Reacquire borrowed fields after mutation.

```cpp
const auto document = GtsJsonParser::loadFile(path);
const auto& entries = document.requireArray("entries", 1);
const auto count = document.int32Or("count", 1, {.minimum = 1});
```

#### Appearance selection

`Appearance.h` from `gravitas_asset_contracts` defines `gts::assets::AssetAppearances`.
`resolveAppearance(parts, appearances, variant)` returns one `PartStyle` per input range.
Defaults start visible with combined color. Each layer applies its optional color
source to all parts, then named material colors and node/material visibility.
Defaults and variants may include `"assignments": [{"slot":"Sculpt","materialId":"6cd0e614-d1bc-47e1-ae8a-4bfc8a049e66"}]`.
In **Materials & meshes**, select a variant and a slot. **Surface** assigns
a saved material. Dragging a material onto the model preview assigns it to the selected slot. **New surface → New** opens a child document. Its first
save returns to the model with one undoable assignment. **Edit** opens the
shared definition for all users. Save the model separately to publish its slots.
Use a unique exported material name on a UV0 mesh. Omit a slot to inherit,
or set its ID to the empty string to restore the exported surface. Shared
materials resolve through `MaterialRuntime::sharedMaterial` in the current
world. Explicit model instance overrides retain precedence.
A named variant applies after the defaults. An empty name selects defaults.
Unknown selections or missing required inputs throw `std::invalid_argument`.
Catalogue entries carry local node and material identities to distinguish
repeated draws of one part from ambiguous names. Only names are persisted.
The same resolver rejects ambiguous selections during editing, cooking and
runtime selection.
Combined multiplies vertex and texture RGB. Solid uses neither. VertexColor and
Texture select one input. Each keeps the material factor, object tint, texture
alpha and shading model. Selection travels with the draw, so shared material
handles can serve different appearances. The explicit vertex-only unlit
material operation remains independent.

#### Asset manifests

`AssetCatalog.h` in `gravitas_asset_manifest` provides a CPU snapshot. Construct
`gts::assets::AssetCatalog` with a resources directory. Use `entries()`,
`resolve({AssetKind::Prefab, id})` and `model(id)` for discovery, locations
and parsed model manifests. The snapshot owns returned references. Duplicate
UUIDs across kinds and missing or wrong-kind lookups throw. Rebuild on reload.

Use `gts::Uuid::generate()` from `Uuid.h` once for a new asset or independent
copy. `Uuid::valid(text)` accepts canonical lowercase UUIDv4 strings. Renames,
moves and ordinary saves preserve identity. Resolve the expected kind and
UUID before passing a file path to a runtime loader. Local node names, marker
IDs, gameplay keys and filenames inside a model package retain their own scope.

Standalone PNG and JPEG files under `textures/`, `pictures/` and `fonts/`
have an adjacent file such as `spray.png.meta`. Store `version` 1, `id`,
`displayName`, a `role` from `assets::textureRoles` and boolean `mipmaps`.
Move each image and its metadata together. A font descriptor under
`fonts/` uses version 2 with `id`, `displayName` and the texture UUID
`atlasId`. The loader resolves `FontAsset::atlasPath` from that catalogue.
Use the `font-atlas` role for the image. Embedded model images stay in the model. Rebuild after changing
import settings. Set `UiImageData::colorSpace` for a linear image preview.

Use model IDs for placements and mesh emitters. For direct file access the
CPU-only `gravitas_asset_manifest` target exposes `gts::assets::loadAssetManifest(path,
output, error)` and `loadAssetManifestOrThrow(path)`. File, JSON and schema
errors include the path and leave the previous output intact. For a known
manifest, `gts::assets::pathRelativeToResourceAssets(path)` returns its
location relative to the assets directory.

Each version 4 manifest names one adjacent source file. For example, an
asset folder containing `arch.glb` can use this `asset.json`.

```json
{
  "version": 4,
  "id": "428918e4-a8ed-4455-9f7d-85ec103388a3",
  "displayName": "Stone Arch",
  "sourceModel": "arch.glb",
  "materialMode": "cooked_mesh_materials",
  "scale": [1, 1, 1],
  "bounds": { "min": [-1, 0, -0.3], "max": [1, 3, 0.3] },
  "baseAtGround": true
}
```

`sourceModel` accepts GLB, glTF or OBJ. `baseColorTexture` names an adjacent
image for the default flat mesh material. The optional `materialMode` defaults
to `cooked_mesh_materials`.

The optional `appearances` object belongs to mesh materials. A flat mesh uses
an empty node name. For a model, use the exported node name, including spaces.
A part identifies all ranges sharing that node and material. Use unique
authored names. The cooker checks choices against drawable geometry after
removing simulation and collision proxies, including in `--validate-only`.
A forced texture requires a base image and UV0. Forced vertex color requires
COLOR_0. Combined accepts missing inputs as white. A whole-asset unlit
texture replacement has no authored parts to select.

```json
{
  "appearances": {
    "defaults": { "colorSource": "combined" },
    "variants": [
      {
        "name": "Light",
        "materials": [{ "material": "Fabric", "source": "vertex_color" }],
        "parts": [{ "node": "Hood", "material": "Fabric", "visible": false }]
      }
    ]
  }
}
```

The other source values are `solid` and `texture`. A variant stores overrides
of the defaults. Names are case-sensitive. Duplicate names, part entries
or material entries in a layer are errors. `validateAppearances` checks
all variants against a part catalogue. `gts::assets::saveAssetEdits(path,
shapes, appearances, parts, expected)` checks the saved baseline, validates
edits, replaces the manifest once and returns the new baseline. It preserves
unrelated fields. The collider-only operation uses the same writer.


- `cooked_mesh_materials` uses the authored materials. Use this for animated
  models and static model packages.
- `unlit_mesh_materials` uses each flat mesh submaterial's base color and
  texture without lighting. Preload or ordinary mesh binding resolves the
  materials in the destination world.
- `unlit_texture_override` requires `baseColorTexture` and replaces the
  entire asset's materials with the specified unlit image.

`preview.cameraDistance` optionally sets a positive minimum initial orbit distance.
Framing fits transformed corners to the viewport aspect, vertical lens and near
clip, leaving five percent on each edge for guides.
The viewer frames the scaled bounds above the grid. The host owns placement,
grounding and gameplay rules. The optional [colliders](#authored-colliders)
array defines the asset's default shapes for scene placement.

Parsing does not require the source model on disk. At setup,
`AssetManifest::runtimeModelPath()` resolves a cooked model package or a
flat mesh under the working directory's `resources/assets/` and throws for
missing output. `gts::assets::cookedAssetName` applies the same stem naming
rules during cooking and lookup. Direct mesh consumers such as
`StaticMeshComponent::meshPath` accepts an
`asset.json` path. Mesh particle emitters use a persistent `modelId` in the renderer module and resolve it against staged resources. Both operations require a flat mesh.

Use `gts::rendering::VisualAsset` to place a manifest in a world with the
renderer geometry and transform features installed. During setup, configure
the target world's model service once with `modelInstances(world, ctx)`.
The context supplies the engine services even for a separate preview world.

```cpp
const auto manifest = gts::assets::loadAssetManifestOrThrow(manifestPath);
const gts::rendering::VisualAsset asset(ctx, manifest);
TransformComponent placement;
placement.scale = manifest.scale;
const Entity prop = asset.instantiate(world, placement);
```

Keep the prepared value for repeated placements. It retains no frame context,
world or entity. Construction resolves paths under `resources/assets` and
requests model packages. The optional third argument is an RGBA multiplier
for the base color of every part, including animated models. It preserves
textures, lighting and emission settings. Set the fourth argument to true to request
unlit rendering. On a model package this selects a single unlit override
using the manifest's base color texture or a solid color.
`asset.preload(ctx)` warms static mesh bindings and shared
materials in `ctx.world` without spawning a prop.

The fifth `VisualAsset` argument selects a named appearance, or defaults to
the asset settings. `gts::rendering::visualParts(world, entity)` returns owned
part descriptions. Pass that list for the same visual to
`setVisualAppearance(world, entity, parts, appearances, variant, preview)`.
The operation returns an owned list of effective styles. The instance-level
`setAppearance` returns a span valid until the next change or destruction.
`loadMeshAppearanceParts(path)` in `MeshAssetGeometry.h` reads a cooked flat
mesh and its materials. `resolveSubmeshMaterialPath(meshPath, reference)`
resolves the material reference relative to that mesh.

For a live color change, include `VisualTint.h` from `gravitas_rendering`.
Pass the entity carrying the `StaticMeshComponent` or `ModelInstanceComponent`.
Other entities throw `std::invalid_argument`. Each call replaces the previous
object tint. It preserves the material's blend mode and does not change
other instances that use the same material.

```cpp
gts::rendering::setVisualTint(world, prop, {0.4f, 0.8f, 1.0f, 1.0f});
gts::rendering::setVisualTint(world, prop, glm::vec4(1.0f)); // Restore authored colors.
```

For a flat mesh using its own materials, `asset.sharedMeshMaterial(ctx, name)`
returns the shared world handle for a unique authored material name.
Repeated use of the same handle is allowed. Missing or ambiguous names fail.
The name comes from `MaterialInstance::sourceName` on cooked materials.

When a caller needs to select clips or own playback, use
`gts::rendering::loadAssetModel(ctx, manifestPath, requiredCapabilities)`
from `VisualAsset.h`. If placement also needs the manifest's bounds or scale,
load it once and pass the `AssetManifest` in place of `manifestPath`.
Both overloads require `cooked_mesh_materials` and return a
`GtsModelHandle` through the same cooked resolution and model request.
Create independent instances with `modelInstances(world).create(handle)`.

Each call to `instantiate` uses the supplied transform as-is and installs the
manifest's local `BoundsComponent`. The caller decides placement, including
grounding and scale variation. A `.gmesh` uses `StaticMeshComponent`. A
`.gmodel` uses one independent `ModelInstanceComponent` for the whole model.
Cooked materials keep their per-part bindings. An unlit texture override
applies to the entire asset. Model request, instance and override failures
throw `std::runtime_error`. Static mesh loading can fail later at preload or
renderer binding. The spawning world owns the entity and its material bindings.

To restyle an existing instance of the same visual, call
`asset.applyMaterial(world, entity)`. This updates the mesh's material
binding or the model-wide override in place. Applying the original
prepared asset restores its manifest settings. The transform, model
playback and owned children survive the change.

#### Cloth surfaces

A version 4 manifest can bind a low-resolution simulation mesh to a visible
garment. Both GLB nodes must be named uniquely, each must own a separate
mesh, and both must use the same skin. For example, add this field to a
skinned model manifest.

```json
{
  "cloth": [
    {
      "simulationNode": "Coat surface",
      "garmentNode": "Coat",
      "layer": 1,
      "simulation": { "enabled": true, "damping": 6, "bend": 45, "thicknessMm": 7, "friction": 0.35 },
      "spheres": [
        { "bone": "pelvis", "center": [0, 0.02, 0], "radius": 0.09 }
      ],
      "capsules": [
        { "bone": "thigh.L", "start": [0, 0, 0], "end": [0, 0.34, 0], "radius": 0.06 }
      ]
    }
  ]
}
```

Author the following point attributes and enable **Attributes** in Blender's
native glTF export. Export the simulation mesh in its bind shape with skeletal
weights. Exclude its baked shape keys. Keep the garment's regular morphs.
All three custom attributes use unnormalized glTF `SCALAR` floats.

| Mesh | Attribute | Values |
| --- | --- | --- |
| Simulation | `_CLOTH_ID` | Stable integer point ID from 0 through 16777215 |
| Simulation | `_CLOTH_PIN` | Skeletal attachment from 0 (free) to 1 (pinned) |
| Visible | `_CLOTH_INFLUENCE` | Cloth deformation influence from 0 to 1 |

Every primitive on a bound mesh needs its corresponding streams. Split copies
of a point must agree on bind position, prepared joint weights and pin.
Use distinct IDs for coincident points that move independently. Each simulation
surface must be connected and consistently wound, without degenerate faces.

`assetc cook-assets` passes `AssetManifest::cloth` to `GtsModelCookerOptions::cloth`.
Both use ordered `gts::assets::ClothBinding` values from `ClothBinding.h`.
The importer stores `GtsClothAttributes` in `GtsModelPrimitive::cloth`. The cook
consumes these streams, removes simulation geometry from visual submission and
writes `GtsModelAsset::cloth` into an optional section of the v2 model bundle. Each
`GtsModelCloth` stores particles and indexed triangles plus a nearest triangle,
barycentric weights, bind-space offset and influence per visible vertex in
combined primitive order. Unbound streams fail cooking. Runtime source fallback
rejects cloth streams because the manifest is required for preparation.

Cooking and layer contacts use `gts::math::projectOntoTriangle(point, a, b, c)`
from `TriangleProjection.h`. Its `TriangleProjection` result gives the closest
point as `barycentric` weights in vertex order and the `offset` from that
point to the query. A collapsed triangle projects onto its remaining edges
or vertex.

`GtsModelInstance::clothGarments()` borrows the immutable definitions in
manifest order for the resource lifetime. `sampleClothTargets(garment, positions)`
writes the current skeletal targets in model space using the instance palette.
Supply a zero-based garment index and a `std::span<glm::vec3>` with one element
per particle. Either mismatch throws `std::invalid_argument`. Sampling leaves
playback unchanged. These targets describe the animated pose before simulation.

For direct surface control without a physics component, evaluate animation
first. Before extraction, call
`setClothSurface(garment, targets, positions)` with the targets sampled for
that pose and the corresponding displaced particle positions. Both spans use
model space and particle order. The instance reads them during the call.
An invalid index, mismatched size or non-finite value throws
`std::invalid_argument` and leaves the previous surface intact.

The instance publishes one model-space position and motion flag per particle.
The renderer shares immutable vertex bindings across instances and uploads
each active surface alongside its instance's skin palette. The skinned vertex
shader reconstructs each moving triangle's bound vertices from barycentric
weights and oriented bind offsets. It computes the correction relative to the
visible vertex's own skinned position, even when the two meshes follow
different bones at a joint. Culling includes the particle bounds expanded
by the largest influenced bind offset alongside the animated mesh bounds.

The shader blends from the morphed, skinned vertex to the simulated surface by the
painted influence. At full influence the surface replaces the animated
position and morph normal deltas, so authored cloth corrections cannot
double the motion. At zero influence ordinary animation supplies both
position and shading. A collapsed triangle retains its bind offset.
Unmoved triangles retain ordinary animation. Equal inputs clear the correction.
Publishing a new pose clears corrections on that hierarchy, so submit each
active garment again after animation advances. A paused pose retains its
surface. Use `clearClothSurface(garment)` to restore ordinary animation
immediately. An invalid index throws `std::out_of_range`.

#### Cloth simulation

Each binding can specify `layer`, `simulation`, `spheres` and `capsules` in the
runtime manifest. Use bone-local metres for a sphere's `center` and for
the distinct `start` and `end` of a capsule's centerline. The spherical
caps extend beyond these endpoints. Radii are positive model-space metres.
Each bone name must identify one node in the garment's animation hierarchy.
These contacts affect cloth particles only. The horizontal floor passes
through the model origin, so place the origin at foot level.

`ClothBinding::layer` is a nonnegative 32-bit signed integer, defaulting to
0. For a coat over a shirt, assign the coat layer 1 and leave the shirt at
0. Wind the shirt's simulation triangles so their normals face outward.
Each tick solves enabled garments from lowest layer to highest regardless
of manifest order. Garments on the same layer move independently. Disabling
a garment also removes it from contact queries.

Movable particles on higher layers respond to the nearest triangle on
each lower surface. The lower garment receives no reaction force. Clearance
adds the two `thicknessMm` values. Friction uses the outer garment's
coefficient and the inner triangle's motion. The solver searches up to
20 mm beyond clearance to recover shallow crossings. A rapid movement can
still carry a particle through a surface beyond that range.

| Simulation field | Default | Range and meaning |
| --- | --- | --- |
| `enabled` | false | Enable this garment on creation |
| `gravity` | 9.81 | 0–30 m/s² along world down |
| `damping` | 5 | 0–30 per second, exponential velocity decay |
| `stretch` | 1 | 0–1000, edge compliance |
| `bend` | 80 | 0–1000, compliance between vertices opposite a shared edge |
| `attachment` | 150 | 0–1000, compliance at half pin weight |
| `thicknessMm` | 0 | 0–50 mm of clearance around contacts and above the floor. Positive values also enable self-collision. |
| `friction` | 0 | 0–1, sliding friction coefficient |

Compliance uses micrometres per newton with unit particle mass. Lower values
give stiffer constraints. A full pin follows its animated target exactly,
a zero pin is free and intermediate weights scale attachment compliance
by `(1 - pin) / pin`.

The solver projects movable particles outside the padded contacts. Where
contacts overlap, it makes up to eight passes to resolve the intersection.
The deepest correction limits sliding relative to the moving contact by
`friction` times the correction distance. Recovery removes outward velocity
from the push so an embedded particle can settle. Thickness is a particle
margin. It does not guarantee clearance for every triangle or visible fold.

Within one garment, a positive thickness separates nearby folds on either
side of the fabric. The solver tests particles against triangles and edge
interiors against each other. It excludes triangles containing the particle
and edges sharing an endpoint. Each pair is tested once per search, even
along shared seams. Corrections move both sides according to their contact
weights, preserve full pins and apply the garment's sliding friction.

The fold target is 1.5 times `thicknessMm`, capped at 65% of the distance
between the contact points in the bind pose. This lets closely spaced
features retain their authored spacing. The solver finds pairs within
2.2 times the thickness at the start of each tick. Each instance caches
candidate pairs with an extra 10 mm of clearance. It rebuilds the list
when the bound on relative particle motion reaches 10 mm or thickness
changes. Moving all particles together leaves the list valid. Each tick,
the solver checks current positions against cached separation directions
and computes exact distances for pairs still in range. The solver keeps
contact directions through the iterations. Up to five extra passes revisit
particles pushed against the body, floor or an inner garment. Fast crossings
outside the search distance and fabric already tangled on spawn can persist.

Use `GtsModels.h` and `ClothComponent.h` to prepare a pattern once per
model and manifest. Each visual entity needs its own model instance and
cloth component alongside the resolved transform.

```cpp
const auto pattern = gts::physics::prepareCloth(model, manifest.cloth);
world.addComponent(visual, gts::physics::ClothComponent(pattern));
```

`listGtsModelCloth(model)` returns views of each garment, name, hierarchy
and hierarchy use in manifest order. They borrow the model resource.
`prepareCloth` retains that resource and shares immutable rest distances,
resolved contact bindings and triangle trees for all garments. Each
instance updates tree bounds for fold and layer queries. Missing
models, garment count or name mismatches, negative layers and ambiguous
or missing contact nodes throw `std::invalid_argument`.

Gravitas calls `gts::physics::advanceCloth(world, seconds, &jobs)` after scene
controllers resolve animation and placement, before extraction. It samples
poses and publishes surfaces on the caller in world order. Two independent
instances can solve concurrently. With at least three workers, the pair
can share one batch of independent fold searches before the first tick.
Each large search has three regions. The solver consumes them in tree order
and resolves lower garments before upper ones. Searches inside concurrent
solves run inline, including those for a second tick.

Standalone hosts can call `advanceCloth(world, seconds)` or
`ClothComponent::advance(instance, placement, seconds)` for one instance.
Both accept a final `gts::JobSystem* jobs = nullptr` borrowed only until
return. Omit it or supply a system with zero workers for serial execution.
All solves finish before return, including when a solve throws.

Use a matching model, invertible placement and finite nonnegative elapsed
time. Garments on one component share a 60 Hz clock. The solver runs two
XPBD iterations per step in model space. It interpolates anchors and contact
endpoints between frame poses at each tick. Particle motion stays in world
space across translations and turns. During a blend, anchors and colliders
follow the final blended pose with continuous particle motion. On an
immediate clip cut, particles follow the pose change in proportion to their
pin weight and retain their velocity.
Between ticks, the display interpolates the last two solved surfaces.
The animated share of each particle's motion follows its current target
according to pin weight. Only the free motion trails by one tick (16.7 ms).
The solver resolves folds and garment layers at 60 Hz. The display also
checks body and floor contacts at the current pose. Display corrections
never feed back into the solver.

New garments start at the animated pose with zero velocity. Each update
accepts up to two steps of elapsed time (33.3 ms) and retains the fractional
remainder. Excess time is discarded to bound catch-up work on slow frames.
Zero time skips integration. Moving the origin more than 0.5 m
in one update or passing more than 0.25 s restarts all garments at the
current pose. A change in `seekRevision()` restarts just the garments on
that hierarchy use.

`ClothComponent::garments()` provides per-instance controls in binding order.
Change `settings` within the ranges above, or set `reset` to restart from the
current pose on the next update. Disabling restores ordinary animation.
`instance.garmentVisible(index)` reports whether any part of the garment is
shown. Hiding every part removes that garment from simulation and layer
contacts at the next cloth update without changing its enabled setting.
Showing it again starts it from the current pose.
`positions()` borrows the current model-space points until the next update.
`edges(index)` borrows the pattern's stretch constraints.
`stepMilliseconds` reports smoothed elapsed solver time per garment and
step. Overlapping fold regions count once, from the first region's start
to the last region's finish. Target sampling, visible deformation and
rendering are excluded.

#### Authored colliders

Version 4 asset manifests and version 8 prefab nodes use the same
optional `colliders` array. The following object shows a solid counter with
a trigger in front of it. Add the field to the manifest or to a node.

```json
{
  "colliders": [
    { "type": "box", "size": [1.2, 0.9, 0.6], "position": [0, 0.45, 0] },
    { "type": "capsule", "role": "trigger", "radius": 0.3, "height": 1.8,
      "position": [0, 0.9, 0.7] }
  ]
}
```

Use `box` with full XYZ `size`, `sphere` with `radius`, or `capsule` with
`radius` and full `height`. The optional `role` is `solid` by default or
`trigger`. Local `position` and XYZ `rotation` in radians default to zero.
Each must be a three-number array when supplied. Unknown shape fields, nulls
and invalid dimensions or transforms fail validation. See [physics contacts](#physics-contacts)
for scale and contact rules.

For an uneven surface, export a separate low-detail mesh object in the same
static GLB as the artwork. Use the object's node name in the manifest.

```json
{
  "collisionNode": "WalkingSurface",
  "colliders": [{ "type": "mesh" }]
}
```

`collisionNode` names one unique node with its own mesh. At least one other
node must provide visible geometry. The cook bakes the node and ancestor
transforms into the collision positions, excludes the mesh from the visual
model and writes a separate `.collision.gmesh` beside the `.gmodel`. A declaration
alone makes the surface available. Add a `mesh` entry to enable it by default
or in a visual node override. It accepts the same role and pose fields as the
primitives. A mesh always uses its visual's declared surface. Groups and
other nodes without a visual can use primitive colliders.

The JSON codec stores an unbound mesh reference. When using the codec
directly, include `AssetColliders.h` from `gravitas_asset_manifest` and use the
owned shapes returned by `gts::assets::resolveAssetColliders(world, manifest, shapes)`
before installation or queries. Pass the selected vector by value or move it
when the authored copy is no longer needed. The first binding loads the
cooked surface. Placements in that world share the geometry and BVH until
world clear. A missing declaration, missing product, wrong node or invalid
geometry fails binding. The renderer never supplies collision triangles.

| Node field | `Node::colliders` | Result on this entity |
|---|---|---|
| Omitted | `std::nullopt` | Inherit the visual's manifest defaults. Other node types have no defaults. |
| `"colliders": []` | Engaged empty vector | Disable collision even if the asset defines shapes. |
| Nonempty array | Engaged vector | Use exactly those shapes. A group can define an independent volume without a visual. |

These settings affect only the node itself. Children of a linked prefab keep
their own settings. A nonempty result creates one static `PhysicsBodyComponent`
and one `ColliderComponent` per entity. Each instance owns its shapes.
Scene placement applies the actual transform once. A direct rendering
`VisualAsset` remains visual-only.

For an attached node, call `node.setColliders(world, entity, catalog, shapes)`
with its live entity and a `gts::scene::ColliderOverride` from the table above.
Passing `std::nullopt` uses the visual's manifest defaults or clears a
nonvisual node's shapes. The operation updates the node and its live collision
in place, preserving the entity and its children. A load or validation failure
leaves the previous settings in effect.

The manifest loader and both `assetc cook-assets` modes validate defaults at
`AssetManifest::scale`. Shapes stay in JSON. To change only the defaults,
call `gts::assets::saveAssetColliders(path, shapes)` with a span of
`gts::physics::ColliderShape` values. It reads the existing manifest, updates
`colliders`, validates the resulting document and replaces the file. Other
fields retain their values. Formatting follows the compact JSON writer.
The return value is the updated manifest. Pass a borrowed baseline as the
optional third argument to reject changes to the asset ID, model source, scale,
bounds, collision node or colliders before patching that same JSON document.

For in-memory documents, [ColliderJson.h](engine/modules/physics/contracts/ColliderJson.h)
exposes `gts::physics::readColliders(owner, placement)` and
`gts::physics::writeColliders(shapes)`. The reader requires the array on
the owning object and checks each shape against the supplied matrix. The
writer returns the array value. Shape errors throw `std::invalid_argument`.

#### Terrain

`Terrain.h` in `gravitas_composition` defines `gts::scene::Terrain`.
The centred XZ patch spans `size` metres (0.5–256 per axis) with `cells`
subdivisions (1–256 per axis). Supply one finite height per intersection
in rows from minimum to maximum Z, X varying fastest. The default is an
8 m square with 64 cells per side. `validate()` rejects invalid grids.
`geometry()` produces upward-facing triangles with UV0 in metres.
Validate a manually populated grid before sampling or stamping it.

Use `Terrain::apply(world, entity, parent)` on a dedicated transformed
entity. It installs a lit dynamic mesh and static solid collider from the
same triangles. Reapply after editing to update both in place. Pass the
intended parent before attachment or `INVALID_ENTITY` at the root.

Use **World → Objects → + Terrain** to add a patch centred on the
document origin. **Details** sets width and depth in metres and the number
of cells on each axis. `Terrain::resample(resolution)` interpolates samples
across the same footprint. Reducing the resolution can lose detail.
Use Undo to return to the exact earlier grid.

Select a patch in **Details** and choose **Raise**, **Lower**, **Smooth**,
**Flatten** or **Restore**. Click for one stamp or drag for a stroke.
Set the brush to **Off** to return to selection and transforms. The cyan
outline follows the selected surface, even under other objects. Each stroke
is one undo step. Radius, flatten level and **Lock rim** width use patch-local
metres. A positive rim protects samples near the boundary. Restore blends
heights towards zero. Strength 1 raises or lowers by 0.2 m per stamp.
`Terrain::stamp(centre, brush)` reports whether samples changed.
`heightAt(localXZ)` follows the actual triangle diagonal and clamps at the edge.

**Paint** blends linear RGB into each vertex. Choose the brush color
in **Paint** and adjust **Tint** to multiply the entire patch. The optional
`colors` field holds one RGB triple per height. Missing paint and `tint`
default to white. UV0 repeats once per local metre along X and Z.
Color edits leave the existing collision mesh intact.

In World, **Details → Hide** temporarily removes the selected terrain
or visual from drawing and picking. Reveal it from Objects or leave World
to restore hidden objects. This does not affect collision or saved files.
**Slopes** marks terrain triangles steeper than the default kinematic
walker's maximum incline in orange. It does not check overhead clearance.

Call `gts::rendering::setVisualVisible(world, entity, visible)` from
`VisualVisibility.h` to change a mesh or model's camera and shadow
visibility. The renderer maintains `HiddenVisualComponent` and invalidates
draw snapshots. Children retain their own visibility.

#### Shared materials

Place version 2 JSON files under `resources/materials/`. Each has a stable
`id` and a nonblank `displayName`. Use `AssetCatalog::material(id)` for the
definition and `resolve({AssetKind::Material, id})` for its source location.
Choose **+ → Material** in Project or open `material:<id>` in Assets.
Preview the draft on a sphere, plane, cube or model. The Inspector lists
authored users. Save writes the definition and its staged surface, while
Save as creates a separate ID. Rebuild to stage sources for game launches.
Use `MaterialResource::save(path, catalog)` and `loadMaterial(path, catalog)`.
Version 2 requires `shader` (lit or unlit), linear RGB `baseColor`, `emission`
and `rimColor` in [0,1], and every field in `surfaceParameters` and
`surfaceTextures`. The latter describe limits and texture roles.
Use UUIDs of compatible standalone textures
or empty strings. Surface maps use UV0. Metallic uses B and roughness G.
A horizontal sRGB ramp enables toon lighting. Keep inactive controls at their
defaults. Unlit uses only base color and its texture.
Run `assetc cook-material <resources> <source> <output resources>` to
write a version 2 cooked material at `materialProduct(output, id)`.
Stage its JSON and import maps with `--texture-role` matching their metadata. Ramps use sRGB and clamp to edge. Texture references resolve
relative to the cooked material and keep their own build dependencies.
Material IDs are unique across folders. Assign materials to model slots.
`CompositionLibrary::placement` accepts models and prefabs only.

#### Viewport editing

The host registers optional viewport descriptions through
`config.tools.markerCatalog.viewport` in `MarkerToolCatalog.h`. Descriptions
use definition-local coordinates. Both World and the isolated prefab stage
use the owning composition draft. Host callbacks borrow their arguments only
for the call and must never retain tool, scene or preview state.

`ViewportEditing::planes` supplies ordered `WorkingPlane` entries. Use unique
nonblank keys, labels, a centre, perpendicular unit axes U and V, positive
half extents and optional lower and upper local Y values in metres.
The editor also offers a horizontal plane with a manual height.

Select a prefab in **World** or the isolated prefab in **Assets**. Under
**Working plane**, choose Surface for normal picking or a plane for ray
placement. Previous and Next step through the host order. Frame retains
the camera direction. Reset returns to Surface. Drop still projects down
onto scene geometry. Plane selection does not edit the document.

**Height slice** in a prefab's Details controls upper and lower world Y
limits in metres. Leave one side unchecked for an open cut. Follow plane
uses the selected plane's suggested limits. Frame slice centres the view
inside the interval. Reset leaves the full scene visible.

`clipping/HeightClip.h` supplies `gts::rendering::setHeightClip` on a
camera entity. Pass increasing world Y limits or an empty optional to clear
them. `activeHeightClip` returns the current camera's effective limits.
Clipping leaves entity visibility, lighting, shadow casters and physics intact.

#### Grid gestures

In `ViewportEditing.h`, `grid` describes the selected plane's editable
rectangle. The origin is the minimum cell corner in plane UV metres.
Indices start at zero, increasing along U and V. Bounds are half-open.
Each operation has a stable key, a gesture and an optional bounded integer
parameter. `paint` receives ordered unique cells and explicit endpoints.
A null output requests a preview only. On commit the output is a private
copy of the draft. Modify the copy and return `changed` only for an accepted
nonempty edit. Return a short diagnostic. The editors cache the proposed
copy until the sample changes and commit it once on release. Rejection
leaves the original and its history unchanged.

The optional `overlay` callback returns an owned `GridOverlay` in definition
space for a plane and selected marker ID. The stroke and proposed composition
are borrowed and nullable. A stroke without a proposal indicates a rejected
or unchanged edit. Supply RGBA vertices, indexed triangles with optional
grid addresses and styled line segments with widths in metres. A triangle
without an address occludes picking. Use zero alpha for pick-only geometry.
The editor batches the overlay, depth tests it and picks visible faces at
the actual hit height, including the current proposal. Empty cells use the
working plane. Visible procedural triangles block grid hits behind them
and can guide water placement without becoming selectable objects.

Set `MarkerType::gridPlane` for groups or patches maintained by a grid brush.
The callback receives a borrowed marker and returns its working plane key.
In World and the isolated prefab stage, these rows use a grid icon. Selecting
one activates its plane and shows the plane, brush and slice controls.
Other guides and location arrows are hidden while focused.
Grid marker types are omitted from manual placement and role menus.
The host owns the hierarchy and writes new patches into it. A stroke
keeps the selected path or its nearest surviving ancestor.
Return a nonempty `GridFeedback::branch` only when the change is confined
to the children of that existing named group. The editors replace just those children
on commit and history traversal.

#### Procedural previews

Set `ViewportEditing::proceduralPrefab` to a definition ID and supply
`procedural` to preview derived geometry in World and Assets. The callback
borrows the current draft, an optional previous draft and a grid key hint
(empty for general changes). Return all parts on first use and changed
parts thereafter. Use stable keys and empty indices to remove a part.
[`ProceduralPart.h`](engine/modules/tools/contracts/ProceduralPart.h)
describes local indexed triangles, texture path and tint. The view computes
bounds and owns the preview entities. Tag the corresponding scene meshes
with `ToolProceduralPartComponent{anchor, key}` so World can hide them while
previewing that placement and restore them on exit or failure. Throw a
diagnostic for invalid geometry. Preview callbacks must leave gameplay
and collision unchanged.

#### Scene composition

Supply `config.tools.markerCatalog` (`MarkerToolCatalog.h`) at startup. Each
`MarkerType` has a stable ID, display label, allowed targets and fields. A field
uses explicit choices, a local marker reference type or inclusive integer bounds.
Preview models use catalogue IDs and a local translation. Optional host functions
snap a position, supply guide boxes or validate a composition by throwing a
diagnostic. These functions receive borrowed values for the call. Keep gameplay
and scene handlers in the application. No host code is needed by the cooker.

`scene::Composition::marker` describes the definition. A `Node::marker` attaches
a type, stable local ID and string fields to a node. `composition.markers(matrix)`
returns borrowed nodes with poses in the supplied placement frame. Use identity
for definition space or the actual placement matrix for a world instance. The
result excludes nested definitions. Resolve a live entity with
`scene::findMarker(world, placement, id)` after each replacement. The same
local ID in two placements identifies two different objects.

Groups never establish marker scopes. A marker on a link belongs to the outer
document. Duplicating the link gives the outer marker a fresh ID. Duplicating
its source preserves the source's local IDs in a separate scope. When extracting
one marked visual, keep its marker and its pose on the new placement. Refuse
extraction or unpacking that would move markers across scopes. Undo restores
the original IDs. A nested setpiece never contributes its roles to a parent.

Select the prefab root to choose a definition marker. Add a location from
**Project → Markers** or **+ Add object**, or choose **Marker → Role** on
a compatible object. Dragging a location onto the viewport asks the host for
a snapped pose. Yellow arrows indicate local +Z. Host guides show the shape
of the placement. Use integer and choice fields to edit values. A reference
field stores its target's local ID and defaults to the first suitable marker.
Deleting that branch selects the root for reassignment and proposes another
matching target when available. Undo restores the previous reference.


Run `assetc validate-project resources` to validate the complete collection
before staging. Collections of fonts or images can omit the model directory.
Individual model packages still use `cook-assets`.

The CPU target `gravitas_composition_io` owns document loading and saving.
Use `gravitas_composition` for instantiation in a rendering world.

Use [`gts::scene::Composition`](engine/modules/composition/SceneComposition.h)
for a reusable prefab hierarchy. The host scene owns
placement and gameplay. A composition describes only authored values. It
can be instantiated repeatedly, including under a generated placement.

```cpp
gts::scene::CompositionLibrary library;
auto gate = *library.prefab("Gate");
gate.placement.position = {4.0f, 0.0f, 2.0f};
const Entity root = gate.instantiate(ctx, library.catalog());
const Entity arch = gts::transform::findAttachment(ctx.world, root, "Arch");
```

Construct a `CompositionLibrary` with the resources directory (default
`resources`). Its `catalog()` indexes models, materials and prefabs. `prefab(id)` loads
a linked definition.
Use `validateProject()` to check prefabs, material assignments and mesh emitter references
and get the direct authored users of each typed key. `load` checks IDs, appearances
and effect files without creating entities. `save(path)` checks the document with the same reader before replacing
the file. Both validate explicit [colliders](#authored-colliders) under their
ancestors. Instantiation validates inherited shapes and linked placements with
their actual transforms. Supply an existing parent directory. File and validation
errors throw. Both operations use version 8 JSON exclusively.

```json
{
  "version": 8, "id": "36f0ef3d-6128-44a7-9995-9d914e8d919a",
  "name": "Gate",
  "placement": { "position": [0, 0, 0], "rotation": [0, 0, 0], "scale": [1, 1, 1] },
  "children": [
    {
      "name": "Arch", "type": "visual", "modelId": "428918e4-a8ed-4455-9f7d-85ec103388a3",
      "local": { "position": [0, 0, 0], "rotation": [0, 0, 0], "scale": [1, 1, 1] },
      "children": [
        {
          "name": "Entrance", "type": "group",
          "local": { "position": [0, 0, 1], "rotation": [0, 0, 0], "scale": [1, 1, 1] }
        }
      ]
    }
  ]
}
```

A root or child may have a `marker` object, for example
`{"id":"guard_1","type":"spawn","values":{"character":"guard"}}`. IDs, type
names and field keys use the composition ID character set. Marker IDs must
be unique within the definition. Values are nonblank strings. Unassigned
references are allowed only while editing an incomplete draft.

The root holds a required nonblank display `name`, `placement` and a `children` array.
A required stable `id` identifies the document independently of its filename and display name. Every `gts::scene::Node`
has a nonblank `name` unique among siblings, a `local` transform relative
to its parent, a `type` and optional `children` following the same rules.
Transforms use three-element arrays for position, XYZ rotation in radians
and nonzero scale. The node's `source` selects its contents.

| JSON type | C++ source | Fields and behavior |
|---|---|---|
| `group` | `std::monostate` | A transform for grouping or for a named location. The host interprets markers. |
| `waterSurface`, `watercourse`, `waterfall` | `Water` | [Cosmetic water](#water-surfaces) with a shared appearance. No colliders or endpoint dependencies. |
| `visual` | `gts::scene::Visual` | A `modelId` selects a manifest. Optional `appearance` selects a named manifest variant. Use either `tint` or `unlitTint` for RGB values in [0, 1]. The default is white with manifest shading. |
| `terrain` | [`gts::scene::Terrain`](#terrain) | `width`, `depth`, `cellsX`, `cellsZ` and row-major `heights`. Terrain owns its collision. Explicit `colliders` are rejected. The collider follows the surface and has no separate editing controls. |
| `pointLight` | `PointLightComponent` | RGB `color` and optional `range`, `intensity`, `falloff`, `enabled`, `priority` and `castsShadows`. Light range and intensity are independent of parent scale. |
| `effect` | `gts::scene::Effect` | An `effectId` UUID, plus optional `enabled`, `intensityScale` and `emissionStrength`. |
| `prefab` | `gts::scene::PrefabReference` | Set `prefabId` to the definition ID. Omit `children`. The placement owns its name and local transform. |

For example, this child places a copy of the gate at the south exit.

```json
{
  "name": "South exit", "type": "prefab", "prefabId": "36f0ef3d-6128-44a7-9995-9d914e8d919a",
  "local": { "position": [0, 0, 4], "rotation": [0, 0, 0], "scale": [1, 1, 1] }
}
```

`gts::scene::validCompositionName` accepts a nonempty ID containing ASCII
letters, digits, hyphens and underscores. The catalogue resolves each prefab ID to its current location. Its
`local` replaces the definition's root `placement`. The gate's children keep
their own local transforms. A `gts::scene::CompositionLibrary` loads each
document once, resolving nested links and rejecting missing files and cycles.
Share the returned immutable definitions across layout and spawning. Start a
fresh library to read edits. To create a link in code use
`PrefabReference{"Gate", library.prefab("Gate")}`.
Saving preserves the reference. Each instantiation borrows the supplied AssetCatalog and creates independent entities and colliders.

On resolved definitions, `spatialBounds(catalog, placementMatrix)` returns
world-axis boxes for each model, terrain, water surface and active collider.
Terrain uses the same surface for rendering and collision. It contributes one
box with `collider == true` when colliders are included. A visual-only query
returns that same box with `collider == false`. Flat surfaces can have zero
extent along an axis. Water contributes only visual bounds.
Node references borrow the resolved composition. Links replace the definition's
placement. Explicit collider lists replace model defaults, including empty lists.
Primitive boxes enclose the transformed local bounds. Mesh bounds require the
catalogue's cooked collision mesh. Pass false as the third argument for visuals
alone. Use `AssetManifestBounds::transformed(matrix)` for a transformed box.
`visualBounds(catalog)` aggregates nested model, water and terrain
bounds in root-local space, with the origin for an empty assembly. Use
`references(prefabId)` to check direct and nested links before placement.
Use `library.placement({gts::assets::AssetKind::Prefab, "Gate"})` or a model
key to prepare a placeable `Node`. Set its local transform and name, then
call `node.instantiate(ctx, parent, library.catalog())`. Pass `INVALID_ENTITY`
for an independent root. Reuse the resolved node and catalogue across spawns.
`node.preload(ctx, catalog)` prepares referenced visuals and particle effects
before placement without creating the hierarchy. Models start with their manifest scale and prefab
links start at identity. A linked node exposes its ID in `CompositionNodeComponent::prefabId`.

`Composition::instantiate(ctx, catalog)` creates a fresh root in
`ctx.world`. `Node::instantiate(ctx, parent, catalog)` adds one named
subtree. Descendants follow [owned child lifetime](#named-attachments-and-lifetime).
Each instantiated node carries a `gts::scene::CompositionNodeComponent`.
Its `kind` identifies a group, visual, light, effect, prefab placement, terrain or water shape
even when the authoring document is closed. The composition root is separate.
Destroying the root removes its descendants. On failure each operation
removes its partial hierarchy and throws. The same names can occur under
different parents. Resolve one level at a time with `findAttachment`.

`Visual::prepare(ctx, catalog)` resolves the manifest to a `VisualAsset`.
Pass an optional pointer to a shape vector to receive the same manifest's defaults.
`Visual::instantiate(ctx, local, catalog)` sets up the model service,
preloads the asset and creates a visual with its default colliders.
The optional fourth argument supplies a `gts::scene::ColliderOverride`.
The fifth identifies the intended parent for placement validation. The caller
owns attachment when instantiating a visual directly.
`Effect::apply(world, entity, catalog)` preloads and assigns the particle
effect to an existing entity.

Models follow **source → canonical import → optional cooking → model
resource → world realization → per-entity instance → extraction**. Right-handed,
Y-up, -Z-forward coordinates and authoritative entity placement are the common
convention. A single static mesh on one identity root cooks to a v2
`.gmesh` with `.gmat` and `.gtex` dependencies. Each range records its own
vertex attributes so paint and UV availability can vary between materials.
Rebuild cooked meshes from source. Readers reject earlier versions.
`SubmeshAssetData::attributes` records the vertex attributes of that range.
`meshAppearancePart(range, material)` in `MeshAssetGeometry.h` describes
the matching flat draw for both validation and loading.
Transformed, hierarchical,
multi-mesh, skinned, morphing and animated models all use the same
self-contained v2 `.gmodel`. It stores typed mesh streams, morph deltas, resolved node weights,
material and image data, nodes, hierarchy mappings, joint bindings and clip
tracks. Cooking embeds external images. Runtime loading rebuilds
compatibility contracts and validates the canonical bundle
before publication. The cooker accepts vertex-color and base texture overrides
only for flat mesh output.

The OBJ/glTF importer implementations expose only their strategy headers; parser
types and format-specific helpers remain private. OBJ validates source indices and
color presence before TinyOBJ triangulation. glTF keeps scene pruning, skin
associations and animation membership at the source boundary. Neither importer
exposes a partial bundle after failure.
Gravitas samples images from the top left. The glTF importer preserves UVs
and tangent handedness as authored. The OBJ importer converts bottom-left
texture coordinates on import.

Each `GtsModelImageBinding::sampler` describes how that binding samples its
image. glTF supports nearest and linear magnification, all six minification
modes, and independent repeat, mirrored repeat or clamp-to-edge on U and V.
Omitted fields use linear filtering, linear mip interpolation and repeat.
An explicit non-mipmapped minification filter uses only the base level.
Invalid sampler references and enum values fail import. Metallic and
roughness channels packed together must use the same sampler.

Flat mesh cooking reuses a `.gtex` for matching image, role and sampler.
Different samplers produce separate texture files using the existing
`defaultSampler` field. Model bundles store the sampler on each
binding and share the embedded image. The loader requires the v2 layout with both
sampler and morph fields. Recook unsupported packages from their sources.

`gravitas_model_serialization` exposes [ModelBundleSerializer.h](engine/modules/model/serialization/ModelBundleSerializer.h).
In `gts::rendering`, `serializeModelBundle(bundle, id)` returns owned bytes.
`deserializeModelBundle(bytes)` returns a validated `GtsModelImportBundle`.
Encoding or decoding failure throws. The codec requires a primary model.
`gravitas_model_cooking` exposes `GtsModelCooker::cookSourceAsset` and
`cookModelBundle`. Both return `AssetCookResult`. Inspect `outputs` for the
published files. Cooking failure clears output entries and retains diagnostics.

`gravitas_asset_contracts` supplies the shared CPU vertex/geometry values,
`MaterialInstanceHandle`, `TextureSampler.h` and `MeshGeometryProcessor.h`.
Link the target for their compiled implementations.
`gts::rendering::TextureSamplerDesc::valid()` checks the filter, mip and address
modes and requires finite maximum anisotropy of at least one.
`prepareMeshGeometry` fills missing normals
and UV-based tangents in the supplied vertices and returns attribute/count metadata;
its normalization and accumulation helpers are private.

`gravitas_cooked_assets` adds `AssetTypes.h`, `MeshAssetGeometry.h`,
`AssetSerializers.h` and `RuntimeAssetPolicy.h`. `AssetReference::fromLogicalPath`
derives a stable ID from the exact path bytes; equality compares both ID and path.
`hasAssetErrors` checks diagnostic severity without retaining the supplied span.
Use `MeshAssetSerializer`, `MaterialAssetSerializer` and `TextureAssetSerializer`
directly for `serialize`/`deserialize` and `readFile`/`writeFile`; the former loader
forwarding headers are removed. Reads return false with an optional error string
and replace the destination asset only on success. Texture serialization currently
supports RGBA8 linear/sRGB payloads with matching color space.
`TextureAssetData::setRgba8Pixels` replaces the mip chain using the assigned
dimensions and sampler. Pass tightly packed RGBA8 bytes, whether to generate
mipmaps, and whether to renormalize normals. Invalid dimensions or byte counts
throw `std::invalid_argument`. Cooking and memory uploads use this same operation.
Byte encoding, dependency-table helpers and cooking caches are private engine support, excluded
from application include paths.

Offline CPU callers can link `gravitas_asset_cooking` for `TextureCooker.h` and
`AssetCooker.h`. Inputs/results own their data; `TextureCookInput::decoded` checks
for dimensions and pixels, and cooking validates their byte count. Result
`hasErrors`/`succeeded` inspect diagnostics; check the owned outputs separately.
The cooker applies role-based color space and sampling, converts single-channel
font coverage to white RGBA with coverage alpha, and renormalizes normal-map mips.
Package publication stages every component before replacement and reports failures;
failed restoration retains the backup directory named in the diagnostic.

From the engine root:

```sh
cmake --build build_release --target assetc
build_release/tools/assetc/assetc import resources/models/cube.obj --output /tmp/gravitas-cube
```

For a collection, run `assetc cook-assets <copied-assets-directory>` on a
fresh build copy. It validates all manifests before cooking. Duplicate IDs,
missing models or declared textures, and source models without a matching
manifest fail the command. Products go beside each copied manifest. A failed
import stops the batch. The cooker publishes each model independently.
The collection cook sets `GtsModelCookerOptions::generateThumbnail` to
produce a small UI texture of the authored mesh in its rest pose. Resolve
it with `gts::assets::expectedCookedThumbnailPath(sourcePath)`. The preview
omits collision proxies and approximates the base material under fixed light.
With thumbnails enabled, `AssetCookResult::visualBounds` measures visible
triangles before preview projection. Set `GtsModelImportRequest::requireEmbeddedResources`
for glTF imports that must reject external buffer and image URIs.

Use `assetc cook-assets <assets-directory> --validate-only` to check the
whole collection before scheduling individual asset directories for cooking.
It checks the same manifests, IDs and input file presence. For assets declaring
`collisionNode`, it also runs the model cook in memory to validate the named
surface. It writes no products and can run on a source tree. Offline callers
can set `GtsModelCookerOptions::collisionNode` and `validateOnly` directly.
`gts::assets::expectedCookedCollisionAssetPath(sourcePath)` resolves the
collision product for a staged source.

`assetc import <source> --output <directory>` supports OBJ/glTF/GLB/image input,
`--importer obj|gltf|image`, `--base-color-texture`, `--vertex-color-only`,
`--texture-role` and `--single-mip`. Texture roles are base-color,
metallic-roughness, normal, ambient-occlusion, emissive, ui, font-atlas, particle
and data. Color space follows role; font/data/normal channels are linear, ordinary
color/UI/particle textures are sRGB. Cooked/requested color-space mismatches reject
rather than reinterpret pixels. Full mip generation is the default; exact UI/font
images can request a single mip.

`GTS_BUILD_ASSETC` controls whether the executable is built when model-cooking
capabilities are available. The CLI keeps option parsing and model/image dispatch
at its entry point. Invalid commands/options print usage and return 1; cooking
diagnostics go to standard error, output records to standard output, and success
returns 0. Existing option ordering and importer/extension selection remain
unchanged. The tool does not depend on the complete runtime or a graphics backend.

Set `GTS_RUNTIME_ASSET_POLICY` to `strict` to require compatible cooked
content or `development` to permit supported source fallback with diagnostics.
Unset uses the build default. Shipping and cooked-only builds reject explicit
development mode. Empty and unknown values fail startup.
Low-level direct mesh fallback is narrower
than complete-model source loading; use the model API for source glTF/GLB.
Define `GTS_SHIPPING_BUILD` or `GTS_DISABLE_RUNTIME_SOURCE_ASSET_FALLBACK` when
building `gravitas_cooked_assets` to enforce cooked-only policy at compile time;
otherwise `RuntimeAssetPolicy.h` operations consult the environment on each call.
Missing/corrupt/unsupported assets produce explicit failure diagnostics; the host
must check them. Source assets are authoring inputs, not disposable build artifacts.

Model requests evaluate policy before consulting cached source representations.
Successful immutable loads and derived geometry remain cached until their engine
services shut down; failures are not cached. Source OBJ requests try compatible
`.gmodel` then `.gmesh` artifacts before development fallback. Source glTF/GLB
requests use a complete v2 `.gmodel` before development fallback.
Explicit cooked requests and selected corrupt artifacts report loading failures.
World material associations publish their cache entries only after conversion, allocation
and required texture/fallback synchronization succeed.

## Tooling, diagnostics and captures

`gravitas_profiling` is a compiled, rendering-independent target available in
reduced builds. `GtsFrameStats` remains a plain observation value. A scene can
implement `ISceneFrameStats`: `populateFrameStats` runs before frame extraction,
and `onFrameStats` receives final submission statistics before profile accumulation.
Controller work counts for transforms, GPU synchronization, dynamic meshes and
material binding belong to the submitting world. Skipped updates contribute zero.
Standalone hosts can consume the latest transform controller result once with
`gts::transform::TransformSystem::takeMetrics(world)`. In a composed frame the
renderer consumes it for the scene statistics.
The optional hooks have compiled no-op defaults. Borrowed statistics last only for
the call; copy values needed later. Accumulation state and console printing remain
engine-private behind `gravitas_profiling_access`. Console reporting retains its
five-second window, timing peaks, latest ordinary counters and existing GPU/
screenshot row conditions; a field in the private `max` record is not universally
a maximum.

`DebugDrawPrimitives.h` exposes `gts::debugdraw::DebugDrawColor` and world-level
`line`, `bounds`, `basis`, `ray`, `frustumFromViewProj`, `frustum` and `clear`
operations. They enqueue scene-local visualization rather than changing mechanics.
Install `DebugDrawSceneFeature.h` with the scene's default selection and drawing
group; repeated installation is ignored. The drawing system consumes queued lines
in color order, reuses unchanged batches and removes empty batches. Cached
outlines are batched separately so moving a primitive does not require
uploading a stationary mesh outline of the same color. Queue storage,
cache signatures, generated render entities and the concrete system are private;
engine tool/physics integrations use `gravitas_debugdraw_access`. Ordinary drawing,
batch construction and feature installation use paired headers/sources.

`PhysicsDebugSceneFeature.h` installs the debug-draw feature before its private
physics drawing controller, preserving registration order. The controller sends
the outlines generated by Physics to debug draw in cyan for every shape on an
entity with `WorldTransformComponent` and `ColliderComponent`. It records shape
and segment counts and drawing time only when a physics service is available.
Visualization leaves simulation and contacts unchanged.

`gravitas_tool_contracts` is core-only and available in reduced builds:

| Contract | Public operation |
| --- | --- |
| `ToolEntityLabelComponent` | Name and category are display and search text. Only `selectable` controls host selection. |
| `ToolGeneratedComponent` | Tag a labelled root for the **Autogenerated** collection in Objects. Declared in `ToolEntityLabelComponent.h` |
| `ToolPrefabAnchorComponent` | Identify a scene-owned placement for in-place editing in World |
| `ToolSceneReloadComponent` | Prepare owned transition data for an editor restart |
| `ToolSelectionProxyComponent` | Route picks on a runtime representation to an authored child of a prefab anchor. Declared in `ToolPrefabAnchorComponent.h` |
| `engineToolsVisibility(const ECSWorld&)` | Owned `optional<bool>` observation: absent, hidden or visible; absence does not install tools |
| `isToolCameraActive(const ECSWorld&)` | Observe camera takeover without internal state access |
| `replaceToolCameraReturnTarget(world, retiring, replacement)` | Replace matching/unset return target while tool camera is active; missing/inactive state is a no-op |
| `ToolSettings`, `gts::tools::ToolWorkspace` | Configure tools on the host and select a workspace for startup |
| `ToolLaunchPreset`, `loadToolLaunchPreset(path, output, error)` | Owned startup/capture values; load failure preserves prior output, with no runtime effects |

Camera identities must belong to the same live world, and a replacement must
remain live until restoration. Visibility, camera takeover and restoration
update before scene controllers. Use `isToolCameraActive` to
decide when to retire a camera whose view the editor should inherit.

The editor reserves the primary mouse button in its input context using
`engine.ui_primary`. Viewport picking and gizmos use the primary button state
from UI dispatch. Tools own selection/gizmo/control state. Gizmos
edit authoritative parent-local transforms and use the same transform resolver;
applications do not write tool-state components or inspect preview caches.
Read-only readiness/frame telemetry belongs to developer observation, not rules.

Apply an owned preset with `GravitasEngine::applyToolLaunchPreset` during startup.
The host handles CLI parsing/initial-scene selection; the preset is not a generic
engine command-line parser. Maintained example presets live in
[presets/tooling](presets/tooling). These presets keep the host's initial scene
and use workspace discovery. Keep presets that target a specific scene, model
or effect in the application. A preset has optional `tools` and `screenshots`
objects. Tools fields include visible, workspace (world/assets/dialogue), scene,
visualEvaluation, debugDraw, gizmos, assetKey and selected
emitter/module. Screenshot fields are enabled, afterSeconds, intervalSeconds,
count, directory and exitAfterCapture. The default workspace is **World**.
Use `model:<id>`, `material:<id>` or `prefab:<id>` for a catalogue entry.
Use `particle:<id>` for an effect and `texture:<id>` for an image.
`particle:*` discovers an effect without a project-specific path.
A target implies Assets and conflicts with any other explicit workspace.
Only effects accept emitter and module selections. Opening the
tools with **F6** always starts on World, including after closing another tab.

The editor keeps the loaded scene in memory across workspace changes.
Only **World** runs the host scene while the editor is open. **Assets** and **Dialogue** suspend scene ticks, controllers and cloth
and hide the scene viewport. Asset and particle previews keep their own
updates. Returning to World resumes the scene without replaying missed ticks.
Click a tab
or use **Tab** to focus the strip, **Left/Right** to move focus and
**Enter** to activate the focused tab with the default bindings. The
outline shows keyboard focus and the top accent marks the active workspace.

**Dialogue** opens [dialogue graph files](#dialogue-graph-files) in a 2D
workspace. Set `config.tools.dialogueDirectory` on your `EngineConfig` to the host's source
directory before constructing the engine. The browser lists `.json` files
recursively, relative to that directory. An empty path disables discovery.
Select `gts::tools::ToolWorkspace::Dialogue` in a startup preset or use
[dialogue.json](presets/tooling/dialogue.json).

Use **+ Conversation** to start a draft. Enter a relative file path
such as `village/arrival` and a unique graph ID. The editor adds
`.json` when omitted. **Create** gives the draft one card named
`start` in World mode. **Save** creates the graph and its presentation
in the corresponding source directories. Discarding an unsaved new
conversation removes the draft.

Select a conversation, then use **Start** or the node list to center a card.
Drag the background to pan, scroll to zoom around the pointer and drag a
card to move it. **Fit** frames the conversation. **Arrange** replaces
the current layout, including authored positions. Drag a right port onto a
card to connect it, onto empty canvas to disconnect, or press **Esc** to
cancel. Gold return links mark loops. `[?]` marks a conditional choice.
The card shows its first condition and a count of additional requirements.

Supply `config.tools.dialogueCatalog` before engine construction to enable
the operation pickers. `DialogueToolCatalog.h` in `gravitas_tool_contracts`
defines the owned `gts::tools::DialogueToolCatalog`. Its `operations` field
is a `gts::dialogue::DialogueOperations` value. The `actions` and
`conditions` lists contain `gts::dialogue::DialogueOperation` values in menu order.
Include `DialogueOperations.h` from `gravitas_dialogue` for the descriptions
and checks without tools. In `gts::dialogue`, call
`collectOperationIssues(operations, graph, issues)` to append the same
diagnostics during loading. `findOperation`, `dialogueHandoff`,
`argumentOptions` and `validArgument` inspect these declarations.
`parseInteger` and `parseBoolean` return optional values using the same syntax.
The host retains cross-field rules and validation against gameplay state.
Use unique callback IDs within each list, a label, a description and
ordered `DialogueArgument` entries. Use each argument's serialized key,
display label and `DialogueArgumentKind`. The editor checks nonblank
`Text`, signed decimal `Integer`, `Boolean` (`true` or `false`) and
`Selection` (one of the supplied `options`). Values remain strings in JSON.
Mark arguments `optional` when the handler accepts an omitted key.
**Default** omits an optional dropdown value. The host registers handlers
separately. The catalogue contains only owned descriptions and options.

Use **On entry** and **On exit** for node actions. Each choice has
**Conditions** (all must pass) and **Actions**. Add, reorder or remove
operations in these lists. With a nonempty catalogue, the editor flags
unknown callback IDs, invalid declared arguments and incorrect handoffs.
An empty catalogue leaves operation validation to the host.

Click a diagnostic in the footer to center its card. **Next issue**
cycles through the remaining messages. A broken port shows **MISSING**.
Reconnect or disconnect it, or use **Set start** for a missing start.
Errors block **Save** and **Play**. Unreachable cards and unlisted
arguments remain editable and saveable with warnings.

For an action that hands control to the host, set `returnGraphId` to the
graph the host later restarts. Add one such action to a choice with no
target. Disconnect an existing target first. The inspector names the
return destination. A green line leads to the current start card for a
same-graph return. Remove the handoff to reconnect the output. This
annotation creates no playback edge and writes no metadata to the graph.

**Find in conversation** filters the node list by ID, speaker, dialogue
or choice text. **Edit** toggles the selected node's inspector. Leave the
speaker blank for narration. Use **+ Node** or **Duplicate** to create a
card with a unique ID. Duplicating copies the node's outgoing links,
conditions and actions. Reordering a choice moves its target and callbacks
with it. **Delete** clears incoming links and removes the card. Use **Set
start** on another node before deleting the start. **Immediate end** is
available on nodes without outgoing links or choices.

**Rename ID** changes a card's ID, start reference, incoming links,
layout key and presentation cue together. Action arguments remain host
data. Use **Copy** for one card or **Select cards** to toggle cards in
a group, starting with the current selection. **Copy** retains the group
when switching files. **Paste** inserts the group as one undo step,
preserving relative positions, internal links, callbacks and staging.
It assigns fresh IDs on conflict. Links leaving the copied group keep
their targets within the same conversation and disconnect when pasted
into another. Inherited World and visual novel modes become explicit
when the destination has a different default. Ambient cards can only
be copied between Ambient conversations.

Each file keeps its draft and **Undo** / **Redo** history across file, tab
and scene changes. One field edit or completed drag is one undo step.
An asterisk marks unsaved work. **Save** validates the graph and replaces
its source JSON, including card positions. If the file's modification time
changed since opening or saving, the editor refuses to overwrite it.
**Reload** reads the file again and clears history on success. With unsaved
changes, click **Discard** to confirm. A failed operation leaves the draft
available. Unsaved edits are lost when the application exits.

Editing and saving never update a scene's registered graphs or invoke game
callbacks. The host chooses how to stage and load the saved files for playback.

**Presentation** opens the conversation mode picker in the node inspector.
Set `config.tools.dialogueCatalog.presentationDirectory` to a separate source
tree. Its default is a sibling directory named `presentations`. Each
[companion file](#dialogue-presentation-files) has the graph's relative path.
Supply UUIDs, names and resolved runtime paths in `dialogueCatalog.images` for the backdrop and
character pickers. A graph without a companion starts in World mode.
**Save** stages both files, checks modification times and sizes against the
opened revisions and publishes the presentation before the graph. A failed
graph replacement triggers presentation recovery. Save errors leave the draft
unsaved and report recovery failures. This does not lock out other writers
or guarantee recovery after a process crash. **Reload**,
**Undo** and **Redo** cover both. Duplicating a card copies its cues and
shares its stage. Deleting a card removes its cues.

Choose **Inherit**, **World** or **Visual novel** per node. Set **Fade (s)**
to zero for a cut. **Copy stage** gives the current node its own editable
copy. Edits to a shared stage affect all nodes using it. Select a character
to edit its image, center and size. **Animate** selects the target for
this node's appearance and shake. The **Ambient** option becomes available
on linear graphs without mode overrides or fades.

Click **Play** on a card to preview the unsaved draft there. **Continue**
and choices follow the graph. Every conditional choice is available.
No game handlers run. A terminal choice ends preview, including a handoff.
**Stop**, **Esc** and reaching the end center the editor on the last card.
Preview uses a separate UI surface with the editor font and a neutral
backdrop. Visual novel stages use their authored backgrounds and portraits.
During preview the engine suspends scene simulation, controllers and cloth
and skips rendering the World viewport. Returning to the graph resumes
the scene. Use normal scene playtesting for in-world visuals, game UI
styling, conditions, state changes and interaction screens.

In **World**, the **Scene** dropdown in the toolbar shows the current host
scene. Open it to choose another registered scene. **Reload** restarts the
current one. A scene change prompts before discarding a dirty World draft.
**Objects** stays on the left. Selecting an object in the hierarchy or viewport
updates **Details** on the right. The active document and its save button
appear above the hierarchy. An asterisk marks unsaved edits.

Drag the dividers to resize either side or the bottom **Project** browser.
Double-click a divider to reset it, or focus it and use the arrow keys.
The browser defaults to two rows of tiles. Use the chevron at the bottom
left to collapse or reopen it. **F11** toggles the expanded
viewport in World and Assets while retaining the toolbar. Isolated prefab
editors share the same arrangement. **Dialogue** keeps its own layout.

Set `config.tools.layoutPath` to a host-selected local file to remember
sizes and Project visibility across launches. An empty path keeps settings
in memory. Version 1 JSON stores positive pixel sizes in `left`, `right`
and `project`, plus `open` for the Project pane. Window limits apply to the
displayed sizes. Temporary viewport expansion is session-local.

The tool shell
reserves **Up/Down** for navigation while it has keyboard focus. Clicking
the viewport returns keyboard control to the camera. When a click changes
focus, **Up/Down** routing switches on release so the click or drag can
finish. Changing scenes preserves the selected workspace and clears the
previous scene's selection. **World → Overlays** controls the viewport guides.
Click a checkbox or its label, or submit the focused row. The menu stays
open for multiple changes. Escape or a click outside closes it.
All overlays start off. **Cameras** shows markers and frustums for other
cameras away from the viewer. **Object bounds** shows the bounds of other
objects. Enable **Lights** and click a bulb to select its point light and show the
world-space range. Markers stay the same size as the camera moves. They
remain visible through geometry and disappear outside the camera view.
**Particle effects** shows one sparkle marker per source.
Select it to show the spawn shapes of its bound layers in violet.
The guides use the source's world transform and instance overrides.
Turning either category off removes its markers, pick targets and guides
without changing light or particle playback.
Guides reset when changing scenes or closing the tools. Setting `debugDraw`
to `false` hides the control. Gizmos remain independently configurable.

In **Assets → Cloth → Mesh**, select a [simulation surface](#cloth-surfaces)
to inspect it during playback or seeking. Under **View**, **Isolate** shows
the wireframe alone, **Overlay** draws it over the model and **Garment**
shows the model alone. Wire colors run from blue (free) to red (pinned).
**Simulate** toggles the selected garment independently. Play the clip
to advance physics. **Reset** returns the garment to the current pose.
Gravity, damping, the three compliance controls, **Thickness** (mm) and
**Friction** edit the live [simulation settings](#cloth-simulation) for this
preview. **Solver** shows the cost per fixed step. Changing clips on the
same hierarchy preserves cloth motion until playback resumes. Seeking or
stepping resets garments on that hierarchy. **Off** hides inspection and
leaves active garments running.

With simulation disabled, **Shift X** tests displacement in metres. Free
points receive the full shift and pinned points stay attached. Intermediate
weights reduce the shift proportionally. Changing the mesh or selecting
**Off** clears the preview displacement. This control does not edit the asset.

With debug drawing enabled, **Assets → Colliders** shows the manifest's
[default shapes](#authored-colliders) at the preview pose. Independently,
**World → Overlays** shows live shapes at their world transforms, including
inherited shapes, overrides and volumes without visuals. **Physics colliders**
shows solid primitives and mesh colliders in cyan. **Triggers** shows trigger
volumes in orange. **Terrain collision** shows terrain edges independently.
Only visible volume guides add pick targets. Ordinary picking and placement
on mesh surfaces still work with guides hidden. Visible collider guides
replace the yellow selection box.

Choose a numbered **Shape** in the Assets inspector or in **World → Details**
for an authored node to highlight it in yellow. **All shapes** restores the
role colors. World lists visible shapes with their original numbers.
With only triggers visible, **Add trigger** creates a trigger. Changing the
selection or hiding a shape clears its highlight. The collision guides start
off and reset when the scene changes or the tools close. Inspecting shapes
leaves the document, preview camera and animation playback unchanged.

In **World → Details**, a visual's **Source** starts at **Inherit**.
Choose **Override** to copy the current shapes into the placement. Editing
an inherited shape does this automatically and keeps the other shapes.
**Disabled** or removing the last shape suppresses the asset defaults.
Use **Add** to start a new list or **Inherit** to restore the defaults.
These changes belong to the active composition and leave the asset untouched.

For a visual with a declared [collision node](#authored-colliders), **Add**
and **Type** offer **Mesh** in both inspectors. The guides trace triangle
edges. World shows the GLB node and triangle count and uses Physics to pick
the surface with guides enabled. Edit the role, offset and rotation as
usual. Meshes support **Move** and **Rotate**. To resize the surface with
its visual, select **All shapes** and scale the node.

For a standalone volume, create a **+ Group**, open **Details** and **Add**
a shape. Keep **Solid** for a blocker or choose **Trigger** for a doorway.
With guides visible, pick a volume in the active document by its oriented
bounds. Volumes without visuals do not provide a surface for placing assets.
Select a numbered shape to **Move**, **Rotate** or **Scale** it independently.
Each completed drag is one undo step. **All shapes** returns the handles
to the node. **Fit to bounds** requires a visual.

In **World → Objects**, click a chevron to expand a branch and click
a name to select it. Search by name or category to reveal matches and
their ancestors, including inside closed scene placements. Clear search
to resume browsing. Large lists are paged. **Autogenerated** starts
collapsed and groups tagged objects without changing transform ownership.
**Details** shows entity IDs, child counts and local transforms. Scene
objects outside the open document have read-only inspector fields.
The active document root exposes its editable placement transform.
You can also pick an object by its bounds. For terrain and mesh colliders,
picking and surface placement use triangle intersections. Other visuals use
oriented bounds. In **Details** for a visual or group, turn **Place** on
and click a surface to move the object. The outline previews the visual bounds.
Toggle **Place** off to cancel. **Ground → Drop** casts down from 0.75 m
above the base to recover slightly buried props. These operations exclude
the selected subtree. Groups use their pivot. **Align** follows the surface
normal. Otherwise placement keeps the object upright. Picking ignores bounds enclosing
the camera ray's origin and gives the active document priority over the host
scene. The handles stay centered on the object's bounds as you move the
camera. For a group without bounds, the editor follows owned branches to
the first bounded parts and averages their centers. For an empty group it
uses the origin. **Move** uses world axes.
**Rotate** and **Scale** use local axes and keep the handle center fixed.
**Snap** quantizes each drag
by 0.25 world units, 15 degrees or 0.1 scale. **Undo** and **Redo** cover
completed drags, hierarchy changes, attachments and property edits, up to 128 edits.

Choose **Prefab** to author a reusable definition or **Scene** to assemble
a room. Both use the same [composition](#scene-composition). In either mode,
drag a prefab from **Project** to insert a linked placement.
Picking any of its meshes selects the placement. **Details** shows the
referenced definition. Expand a linked placement to inspect its contents
read-only. Use **Edit prefab** to open the shared source in Assets. The Inspector
shows its direct authored users. **Make unique** writes a new definition and
relinks only the selected placement. **Unpack** changes the link into a group
with the same transform and one level of editable contents. Nested links stay
linked. A definition that owns markers must keep its scope. **Save as** copies
the active document with a new ID and leaves existing references intact.

Use **Ctrl+click** to toggle objects and **Shift+click** to select a hierarchy
range. Both work in the viewport and hierarchy. A selected branch counts once,
including all its descendants. Click empty viewport space to clear the selection.

Choose **Save prefab** beside **Add object**. Preview the bottom center,
selection center or active object pivot in the common parent's coordinates.
**Replace** inserts one link. Turn it off to create only the file. Undo
restores the original branches and selection and keeps the new file.
Save the parent separately to persist the replacement. Changes to a saved
child refresh dependent previews while keeping parent drafts and history.
Use **Reload** to rebuild game-owned placements. To rebind an in-memory
draft against a current catalogue, call `CompositionLibrary::resolveReferences`
on a copy and accept it after validation. External edits to dirty sources
require resolving the conflict before publishing.

Right-click an authored child in **Objects** or press **Shift+F10** on its row to
**Rename**, **Duplicate**, **Group** or **Remove** it. **Rename placement**
changes only that instance's name in the scene. **Rename prefab** on a
definition root opens it if necessary and edits the shared display name.
Save to persist the label.
**Details** shows the source file. File names and links stay unchanged.
Generated geometry is read-only. **Group** wraps the object in a new folder
without moving it. Undo removes the folder in one step. Choose **Particle effect / Create new** in **Attach** or **+ Add object**
to open a child effect. Save the effect to return and attach it in one
undoable edit. Discarding the child leaves the parent unchanged. Removing
the target cancels the assignment.
Use **+ Add object** for a group, terrain, point light, particle effect,
model or linked prefab. Select the root to add top-level objects. Adding a child
to a link creates a group around the link and its local sibling. **Duplicate** copies the subtree
at its current pose, keeping any prefab links. **Delete** removes the
selected editable subtree outside text fields and dialogs. Neither removal
operation deletes source assets. Drag an authored row onto another or use **Details → Parent** to move an object
under a group or back to **Root**. This preserves the world pose and rejects
duplicate sibling names, cycles and transforms that require shear. Edit
local position, rotation in degrees and nonzero scale in **Details**.

The collapsible **Project** panel spans the bottom of World and Assets.
Choose a folder or search. Click a tile to select it. Double-click or right-click and choose **Edit**. In World drag a model or prefab thumbnail over a surface to
preview its placement. A prefab drag shows model geometry and bounds.
Release to create the linked instance, including its lights and effects.
In World or an isolated prefab, choose the bulb filter and drag **Point Light**
to a surface or the floor grid. It uses the same defaults as **+ Add object**.
Adjust color, range and intensity in Details. The light belongs to the prefab.
Save a customized light as part of a prefab to reuse it.

Drag a saved project **FX** tile onto a surface or the isolated editor's
floor grid to add a standalone effect under the document root. The drop
point sets its position. Adjust the selected effect with the gizmo or
**Details**. Use **Details → Attach** to parent an effect to an object.
Runtime-only effects need a project copy via **Save as** before placement.
Escape or releasing over UI or empty space cancels the drag. Before opening or
creating a document, dropping onto a scene prefab opens its definition
for editing. Save or revert asset edits in **Assets** before placement.

Both Project and **Assets → Add to World** keep the selected variant
and exclude the temporary preview color. The World visual inspector
changes **Variant** in place.
Prefab files store its exact name, omitting the field for the default.
Update references after renaming or deleting a variant. Missing variants fail
instantiation.

**Assets → Add to World** places a visual or linked prefab three units along the camera's
center ray. It aligns the base to the nearest selectable bounds below the
drop point when available. Further additions join the active document. Use
the root to move the group.
Edits to other live scene entities stay in that scene. **Save** records
only the active composition. World records completed
editor changes in its document. Transient simulation changes are excluded.

Select an authored visual. In **Details**, choose **Visual** to replace
its asset while retaining the part name, local transform, tint override,
collider override and named children. Inherited shapes follow the new asset.
The replacement gets a new entity identity. Undo and redo also replace the entity.
The original stays in place if preparation fails. The inspector and gizmo keep
the last valid pose if a transform would invalidate a collider on the selected
object or a descendant.
Edit **Color** to tint a static mesh or animated model. Toggle **Unlit** to bypass scene lighting.
To attach a point light or a complete particle effect to a visual or group,
enter an optional attachment name before choosing from **Attach**. An empty
field generates a unique name. New attachments start at the top center of
a visual's local bounds or at the origin of a group.
Select a child in **Objects** to move it, remove its subtree or edit
its settings in **Details**. Effect controls change that instance
only. Edit the file itself in **Assets**.

World shows the active definition in **Objects**. **Save as** on an
unnamed arrangement opens the same creation dialog for a prefab.
Use ASCII letters, digits, hyphens or underscores for the ID. Open existing
files in Project and choose **Edit in World**. Saving preserves the ID and
location across display name edits. Linked placements cannot contain their own
definition. World checks the source revision before publication. A failed
save keeps the draft. Opening another placement in World or changing host
scenes prompts before discarding unsaved edits. Choose **Cancel** to
keep editing or **Discard** to proceed.

**Reload** restarts the current host scene. World prompts before
discarding unsaved edits. It reads the saved document and its linked
definitions from the project, then restores the camera, open document,
expanded branches and surviving selection by attachment name. A successful
restart clears World undo history and can reset gameplay. A failed
preparation leaves the live scene and undo history intact.

Hosts that depend on authored data can install a
[`gts::tools::ToolSceneReloadComponent`](engine/modules/tools/contracts/ToolSceneReloadComponent.h)
singleton. Set `prepare` to a callable taking the current controller context
and a `gts::scene::CompositionLibrary&`. Both are borrowed for the call.
Load checkout definitions through that library, validate host bindings
and return owned `GtsSceneTransitionData` for `onLoad`. Throw with the source
and cause to cancel before teardown. Consume the prepared values on load
so later file edits cannot change them. Ordinary scene changes use normal
host resource lookup. Reload does not recook assets or provide rollback
after scene teardown.

Use the tools toggle (default **F6**) in World to play the running host scene.
Toggle again to rebuild the active composition from its in-memory edits
and keep its undo history. The composition receives fresh entity identities.
The host's player, simulation and other live objects continue from their
current state. Save before changing host scenes.

To edit a placement supplied by the scene, give a transformed anchor a
`gts::tools::ToolPrefabAnchorComponent` and attach the instantiated prefab
under its persistent ID. For example, given the prefab ID `Gate` and
a scene-authored `TransformComponent origin` use

```cpp
const Entity anchor = ctx.world.createEntityWith(origin, gts::tools::ToolPrefabAnchorComponent{"Gate"});
gts::scene::CompositionLibrary library;
const auto prefab = library.prefab("Gate");
const Entity gate = prefab->instantiate(ctx, library.catalog());
gts::transform::attachOwnedChild(ctx.world, gate, anchor, "Gate");
```

Track the anchor for the scene lifetime. Expand its placement in **Objects**
or select a child from search results to open the prefab for editing.
World replaces the placement in place and prompts before
discarding unsaved edits. Collapsing the open prefab preserves its edits.

On a runtime actor, add `gts::tools::ToolSelectionProxyComponent{anchor, "guard_1"}`
to represent a marker with local ID `guard_1` in the anchor's placement. World
resolves the ID through the anchor after each replacement. When enabled and
resolved, the actor shares the marker row. Picks on the actor or its descendants
select that marker. Rename and reparent freely within the definition. Set `enabled` to
false when the actor moves independently. The host owns the actor's pose,
lifetime and binding state. Selection never reparents the actor.

Use a unique anchor ID within a world. Ambiguous loads fail. **Save**
uses the original ID and stores the prefab transform relative to the
anchor. Loading another group leaves the scene placement in
place, restoring its saved version if edits were discarded. Destroying
the anchor ends the edit session and removes the assembly. Save before
unloading or regenerating the scene.

In **Project**, scroll with the wheel. Use the icons to filter by kind.
Hover or focus for the full label. Clearing search leaves the selected kind
and folder in place. Drag a texture onto a compatible material or particle
texture dropdown, or choose its name in the list. Markers are available in
World and in composition documents.
**Search project** matches names, typed keys and resource paths without
regard to ASCII case. **Enter** finishes text entry and **Esc** cancels
it. Filtering or selecting a tile leaves the open draft and Save target
unchanged. Right-click a preview or press **Shift+F10** on a focused tile.
Choose **Edit** to open its editor. Marker and light templates offer **Add**.
Double-click and keyboard activation invoke the same action. Escape closes
the menu without modifying the document.

Assets discovers project files on entry and refreshes the catalogue about
once a second while active. A preset's `assetKey` can open a document
outside the visible rows. Changes to file names, sizes or modification times
refresh discovery and preserve open drafts. Resolve project validation
errors before placing assets.

In the Assets document strip, **+** opens Create and **Save as** copies the
active document under a new identity. Page with the arrows. The **x** closes
the active tab. An asterisk means unsaved edits. Use **Ctrl+N**, **Ctrl+S**,
**Ctrl+Shift+S**, **Ctrl+W**, **Ctrl+Tab**, **Ctrl+Z** and **Ctrl+Y** for
new, save, save as, close, next tab, undo and redo. Text entry and dialogs
take priority. World uses **Ctrl+S** to save the active composition. Its first
save prompts for a destination.

**Used by (authored)** lists direct references from compositions, model
appearances and mesh effects.
Game-selected IDs are outside this list. **Edit in World** opens a prefab's
shared definition. Save or discard edits to a different World definition first.
In Assets, open the prefab directly to edit it in isolation. Use the
left hierarchy and right Inspector, **Frame** to center selection, right drag
to orbit, middle drag to pan, and the wheel to zoom. Drop a resource onto
a surface or the floor grid. For a selected model, **+ → Prefab → From model**
places it at the origin with its authored scale and selected variant.
Both views use the same draft, revision and undo history. World links update
on returning to the active placement. Use **Reload** to rebuild gameplay.
The camera frames transformed model and terrain bounds.

Drag the model to orbit and scroll over the preview to zoom. The
inspector groups the manifest, files and render settings under collapsible
headings. File paths are relative to `resources/assets`. The status bar
shows the selected manifest's location or the latest edit status. The browser uses
`VisualAsset` and the same model extraction and culling as a runtime scene.
A valid manifest can reference a missing mesh or model. The preview shows the load
error. After fixing the asset, select the row again to retry.

In **Assets → Materials & meshes**, choose **Default** or a named variant.
**New** inherits the defaults. **Copy**, **Rename** and **Delete** edit the
selected variant. Update placement references when changing a name.
**Preview** temporarily overrides all RGB sources in the isolated viewer.
Missing inputs appear white in preview. An authored selection requires the
corresponding inputs for every affected range. **Add to World** uses the
saved variant and waits for World to publish the scene camera.
**Base RGB** and the selected material’s **Color** edit the draft. The input
summary reports authored paint, base texture and UV0. Toggle **All parts**
for a material or individual nodes for a model. **Reset** clears visibility
edits in the current layer. These edits share history with colliders and
keep the camera and current animation time.

Enable **Colliders** in Assets to edit [default shapes](#authored-colliders)
in a project manifest. Staged copies are read-only. Use **Add** for a box,
sphere, capsule or declared mesh. Select a numbered **Shape** to edit its type, role,
dimensions, local offset and rotation. Distances use model units and
rotation fields use degrees. Changing **Type** starts with the new shape's
default dimensions. **Edit** offers **Fit to bounds**, **Duplicate** and
**Remove**. Fitting uses the manifest's local bounds. Physics checks the
proposed shape at the asset's scale before it enters the preview or history.

An asterisk marks each unsaved asset. Switching rows or tabs retains drafts.
**Undo** and **Redo** apply to the displayed asset, with up to 128 edits
per asset. **Save** writes the edited colliders and appearances through the manifest
writer and retains undo history. A conflicting change on disk blocks saving.
**Revert** reloads the manifest from disk and clears that asset's history.
If the project manifest disappears, its draft retains the row and history.
Restore that file to resume saving or choose **Discard** to release the row.
A staged copy cannot replace the draft or receive its edits.
Collider edits, saves and reverts preserve the orbit, zoom and playback
when the visual inputs stay the same. Save or revert before using **Add to
World**. Existing placements keep their instantiated shapes until rebuilt.
Rebuild the application to stage saved edits for the next launch.

For assets with playable clips, expand **Animation** in the
inspector. The first clip starts paused at zero. Choosing another **Clip**
resets the preview to its first pose and preserves orbit and zoom. The
preview has its own instance, independent of actors in the scene. Switching
tabs freezes the preview until you return to Assets.

**Time** shows elapsed and total seconds. Drag the slider to pause and
preview poses as you move. Release anywhere to keep the pose or press
**Esc** during the drag to restore the starting time and stay paused.
With the slider focused, **Left/Right** step by 0.01 seconds. A clip with
zero duration shows its pose and time without a slider or playback buttons.

The six buttons below **Time** are **Jump to start**, **Previous sample**,
**Play backwards**, **Play forwards**, **Next sample** and **Jump to end**.
Jumps and sample steps pause on the chosen pose. The two play buttons let
you change direction from the current pose. Playback loops in either
direction until paused. The active button becomes **Pause**.
Playing backwards from zero starts at the end, and playing forwards from
the end starts at zero. Hover or focus a button for its tooltip. Use
**Left/Right** to move between buttons and **Enter** to activate one.

Navigating a preview in **Assets** leaves the World
camera and scene selection unchanged.

Use **Project → Particle effects** to find effects. A preset with `particle:*` opens the
first discovered effect. A specific target reports an error if it cannot
open. Discovery preserves the current draft. Use **Reload** to read
external edits to that file.

In an effect document, select an emitter on the left. Choose the
**Module** dropdown in the right inspector above its parameters.
Each list and the inspector scroll independently. The wheel over the
preview zooms the camera. **Pause** and **Play** control playback.
**Restart** resets the simulation. The count shows rendered particles
against the capacity of enabled emitters with valid programs.

Changing scenes keeps the open particle file, unsaved edits, selected
emitter and module, and playback settings. The new scene starts a fresh
preview from the in-memory effect when you return to Assets. A scene
change never saves or reloads the file.

Use the green **+** in Project, the document **+** or **Ctrl+N** to start a prefab,
material or particle effect. Choose a display name and folder. Check the
derived destination before creating. New documents stay in memory until
saved. **Folder** creates the directory immediately. A new effect starts
with one emitter. **Save as** copies an effect including unsaved edits.
**Save** checks the project revision before publication. For a runtime copy use **Save as** to create an editable project effect. **Reload**
discards unsaved edits. Switching effects preserves each draft, undo history, camera and emitter selection.

Choose **Import model** or **Import texture** in the same menu or use
**Create or import here** in the selected folder. Browse from the project
directory, using **Parent folder** for files elsewhere. The importer copies
a self-contained GLB into a model category, measures its bounds and stages
the cooked package. For PNG and JPEG select the usage separately from the destination.
Use **Texture import → Replace** with a matching extension to retain the
texture UUID and settings. Restart to refresh cached previews.
Open a saved model and use **Manifest → Replace** to reimport a GLB.
This preserves the ID, assignments, cloth, colliders and variants. Keep
exported slot and animation names. Restart to refresh cached geometry.
Use a working directory separate from the source checkout for staging.

**Add** and **Duplicate** create a separately editable emitter with a
new ID. **Rename** preserves the ID. **Remove** asks for confirmation
and keeps at least one emitter. These edits change the preview and
remain in memory until saved.

Click a heading with a chevron or focus it and press **Enter** to
collapse or expand its rows. The inspector remembers the Emitter and
Module headings across selections. Parameter sections remember their
state separately for each module type. The **Base tint** swatch remains
visible when its rows are closed. Diagnostics always stay expanded.
These choices belong to the inspector and are never saved to the effect.

The inspector supports emitter and module toggles and step controls for
particle capacity, emission rate and lifetime bounds. Click a numeric
value, or focus it and press **Enter**, to select its text.
Use **Left/Right**, **Home/End**, **Shift** to extend a selection,
**Ctrl+A** to select all, and **Backspace/Delete** to remove text.
**Enter** applies a valid value. Invalid drafts stay open for correction.
**Esc**, **Tab** or clicking away discards the draft.
**Max particles** accepts whole numbers from 1 to 4096. Drag the
**Emission rate** slider from 0 to 512 or use **Left/Right** for steps
of one. The field shows the draft while dragging. Release to apply it
to the simulation or press **Esc** to cancel.

Select **Spawn** to edit **Intensity** (0–2.5) and **Effect scale** (0–4)
by typing or in steps of 0.05. Intensity affects continuous emission and
opacity. Effect scale changes particle size. Both values belong to the
selected emitter's Spawn module. Disabling the module keeps these values
read-only until it is enabled again. Emitter controls shared with Spawn
and Lifetime appear once at the top.

Select **Shape** and open the dropdown to choose Sphere, Box, Disc,
Cylinder or Ring. Only the current shape's dimensions are shown. Type
values or step by 0.01. Box dimensions are half extents on each axis.
The inner ring radius cannot exceed the outer radius. Switching shapes
keeps the previous dimensions, including through save and reload.

Select **Color** to edit **Base tint**. Type a channel value from 0 to 1
or use the sliders in steps of 0.01. During a drag, the swatch and number
show the draft. Release to restart the preview with the new tint or press
**Esc** to cancel. Editing a channel leaves the other channels, lifetime
gradient and alpha curve intact.

The swatch shows the authored tint. Particles apply hue and value
variation at spawn and multiply the tint by the lifetime gradient.
The alpha curve and emitter intensity also multiply opacity. The texture
modulates the result, so the preview can differ from the swatch.

Other module parameters, the stage and compiler diagnostics are read-only.

The browser and status bar distinguish **Runtime** and **Project** files.
The editor resolves the destination when it opens a file. **Save** checks
the original modification time and size before replacing it. Conflicts
preserve the draft. **Reload** discards unsaved edits. Save
or reload before opening another effect. Files in the build tree and
the source tree are separate editing targets.

The editor uses an [Open Sans SemiBold bitmap atlas](resources/fonts/open_sans_ui.font.json)
with printable ASCII coverage. The [font license](resources/fonts/open_sans_ui.LICENSE.txt)
ships alongside it. The editor loads this font from the engine's resources.
Game and VN font selection remain independent.

Preset loading checks inspection/read/close failures and preserves the previous
output on failure. Paths resolve from the working directory first, then the project
root for missing relative paths. Workspace aliases remain case-insensitive; their
lookup table is compiled inside the loader rather than exposed in the enum header.
Scene selection remains host-owned startup metadata and is not included in
`ToolStartupOptions::hasAnyToolState`.

`EngineToolRuntime.h`, execution inputs, browser sessions, workspace state and preview
coordination remain engine-private. `gravitas_tools_runtime_access` supplies the
runtime include directory only to engine composition; applications use tool
contracts and `GravitasEngine::applyToolLaunchPreset`. Ordinary string, browser,
workspace and preview operations use paired headers/sources. After a scene reset,
preparation applies pending startup options and supplies visibility and viewport
state before scene loading. Each frame prepares that state before input
dispatch. A tab change also updates the viewport that frame. The shell and
camera run before scene controllers. Gizmos, debug-draw authoring, picking,
selection highlighting and debug-draw realization follow scene controllers.
Selection uses a single bounds outline even when general debug drawing is
disabled. Selecting the open composition root draws one enclosing box for
its contents. Individual selections keep their own outlines. Visible
collider guides replace the outline for a selected collider.
The runtime flushes and times each tool controller, then captures
persistent state. Closing the editor releases both previews.

Camera control, input capture, picking, gizmos, debug drawing, particle editing and
retained tool panes use private paired headers/sources. The shell's lifecycle,
commands, view construction and property rules have separate implementation files.
Only template widget implementations and compile-time theme values remain in
headers. Workspace pane roles are direct value transformations; applications do
not import layouts or pane implementations. Selection observations borrow a const
world. Retained property rows own their accepted descriptors for subsequent events;
the shell composition borrows its owner's font until it is destroyed.

Asset and particle previews use the scene renderer's camera installation.
Their independent worlds share grid-line geometry and publication. The
current center pane sets the preview target size and camera aspect. The
renderer keeps the preview texture ID stable across resizes. The runtime lends
the graphics resource provider to the previews at startup. Shutdown clears
both worlds before rendering teardown. Asset framing and placement share the
same scaled bounds while preserving grounding, orbit defaults, grid/material rules
and signature-based refresh behavior. Resource, entity and UI identities remain
local to their owning world/session.

Tool visibility edges remain latched per frame. Particle changes pass through named
session operations. Saving recompiles an owned copy, clears external effect
references and publishes the saved copy only after a successful write. Existing
dirty-file protection, reload and playback policies remain unchanged.

In a DungeonCrawler checkout, from its `build/src/`:

```sh
./DungeonCrawler --tooling-preset=engine/presets/tooling/world_viewer.json --screenshot-directory=/tmp/gravitas-world-capture
```

That host resolves preset paths against its configured project root when needed.
Its scene-specific presets live in the application `presets/` directory. Capture uses the
renderer-owned path and asynchronous PNG writer, with exit after writes drain;
presets do not simulate UI clicks. Inspect the saved PNG to validate appearance,
and use actual interaction/state tests for behavior. Preset capture success alone
does not verify transactions, collision or input gating.

## Extending and checking an integration

Keep application rules in the application. Select the owning engine capability,
include its supported declarations and honor its borrows/identity scope. When a
needed operation is missing, extend that capability's public contract and paired
implementation; do not reach through a public type into a private cache/backend.
Update this reference with an API change and validate the affected behavior in a
real consuming application. Keep build declarations explicit and simple; no role
manifest or generated target model is required.

Build the standalone engine from its root with a compatible tree:

```sh
cmake -S . -B build_release -DCMAKE_BUILD_TYPE=Release
cmake --build build_release --parallel
```

Capability options retain their actual dependency conditions; public headers and
PUBLIC/PRIVATE target dependencies express the normal consumer boundary. The old
engine tests, benchmark applications and source-scanning build checks are retired.
A standalone build produces engine libraries and, when enabled, `assetc`; it does
not launch a demo application. Build/run a consumer to verify lifecycle, interaction,
asset failures and rendering, rather than treating compilation alone as runtime proof.

This boundary organizes the current engine; it does not promise drop-in binary
compatibility with another engine. Replacing Gravitas still requires adapting ECS
identity/access, scenes/execution/input, physics, resources/rendering, UI/VN and
platform/tooling. Keeping rules, durable values and semantic interaction vocabulary
separate makes that work identifiable without adding a second engine prematurely.
