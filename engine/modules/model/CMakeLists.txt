add_subdirectory(domain)

add_library(gravitas_model_contracts STATIC
    public/GtsModelRequest.cpp
    public/GtsModelRequestResult.cpp
    public/GtsModelClipReference.cpp
)
target_link_libraries(gravitas_model_contracts PUBLIC gravitas_model_domain)
target_compile_features(gravitas_model_contracts PUBLIC cxx_std_20)
target_include_directories(gravitas_model_contracts PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/public")

add_library(gravitas_model_controller_contracts STATIC internal/context/GtsModelControllerContext.cpp)
target_link_libraries(gravitas_model_controller_contracts PUBLIC gravitas_core)
target_compile_features(gravitas_model_controller_contracts PUBLIC cxx_std_20)
target_include_directories(gravitas_model_controller_contracts PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/internal/context")

add_subdirectory(import)
add_subdirectory(processing/geometry)
add_subdirectory(processing/image)
add_subdirectory(serialization)
add_subdirectory(cooking)
add_subdirectory(loading)
add_subdirectory(realization)
add_subdirectory(runtime)
add_subdirectory(world)
add_subdirectory(extraction)
