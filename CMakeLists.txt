cmake_minimum_required(VERSION 3.24)
project(LunaFlow VERSION 0.2.0 LANGUAGES C CXX)
if(NOT WIN32)
  message(FATAL_ERROR "LunaFlow requires Windows and DirectX 11.")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Ship self-contained Windows binaries, including the stdio assistant.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_FBX_IMPORTER ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_GLTF_IMPORTER ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_OBJ_IMPORTER ON CACHE BOOL "" FORCE)
set(ASSIMP_NO_EXPORT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ALL_EXPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_FBX_EXPORTER ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
FetchContent_Declare(assimp URL https://github.com/assimp/assimp/archive/refs/tags/v6.0.4.tar.gz
  URL_HASH SHA256=afa5487efdd285661afa842c85187cd8c541edad92e8d4aa85be4fca7476eccc DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(assimp json)
include(cmake/AssimpFbxCurves.cmake)

add_library(lunaflow_core
  LunaFlow/Core/MotionRetarget.cpp LunaFlow/Core/MotionRetarget.h
  LunaFlow/Core/HumanoidMap.cpp LunaFlow/Core/HumanoidMap.h
  LunaFlow/Core/LimbIK.cpp LunaFlow/Core/LimbIK.h
  LunaFlow/Core/AutoRig.cpp LunaFlow/Core/AutoRig.h
  LunaFlow/Core/DefaultCharacterRig.cpp LunaFlow/Core/HumanoidSkin.cpp LunaFlow/Core/SkinContact.cpp
  LunaFlow/Core/RigChecks.cpp LunaFlow/Core/RigFit.h
  LunaFlow/Core/Particles.cpp LunaFlow/Core/Particles.h
  LunaFlow/Core/Animation.cpp LunaFlow/Core/SceneImporter.cpp LunaFlow/Core/ClipIO.cpp
  LunaFlow/Core/Courier.cpp LunaFlow/Core/UnityInstall.cpp
  LunaFlow/Core/DemoScene.cpp LunaFlow/Core/Scene.h LunaFlow/Core/Primitives.cpp LunaFlow/Core/Primitives.h
  LunaFlow/Rendering/ViewportInteraction.cpp LunaFlow/Rendering/ViewportInteraction.h
  LunaFlow/App/EditorSettings.cpp LunaFlow/App/EditorSettings.h LunaFlow/Core/EditorCommands.cpp LunaFlow/Core/EditorCommands.h
  LunaFlow/Core/ProjectIO.cpp LunaFlow/Core/ProjectIO.h LunaFlow/Core/Serialization.h
  LunaFlow/Core/SceneExporter.cpp LunaFlow/Core/SceneExporter.h LunaFlow/Core/SceneAssembly.cpp LunaFlow/Core/SceneAssembly.h
  LunaFlow/Core/UnityPackage.cpp LunaFlow/Core/UnityPackage.h LunaFlow/AgentBridge/AgentSession.cpp LunaFlow/AgentBridge/AgentSession.h
  LunaFlow/AgentBridge/EditPlan.cpp LunaFlow/AgentBridge/EditPlan.h LunaFlow/AgentBridge/AgentProcess.cpp LunaFlow/AgentBridge/AgentProcess.h
  LunaFlow/AgentBridge/AgentConfig.cpp LunaFlow/AgentBridge/SceneRequest.cpp
  LunaFlow/AgentBridge/McpPipe.cpp LunaFlow/AgentBridge/AgentConfig.h LunaFlow/AgentBridge/McpPipe.h)
target_include_directories(lunaflow_core PUBLIC LunaFlow)
target_link_libraries(lunaflow_core PUBLIC assimp::assimp nlohmann_json::nlohmann_json windowscodecs ole32 advapi32)
target_compile_definitions(lunaflow_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)

add_library(lunaflow_render LunaFlow/Rendering/RendererDX11.cpp LunaFlow/Rendering/RendererDX11.h LunaFlow/Rendering/Shaders/Skinned.hlsl)
set_source_files_properties(LunaFlow/Rendering/Shaders/Skinned.hlsl PROPERTIES HEADER_FILE_ONLY TRUE)
target_link_libraries(lunaflow_render PUBLIC lunaflow_core d3d11 d3dcompiler dxgi windowscodecs ole32)

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
add_library(lunaflow_imgui ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_win32.cpp ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(lunaflow_imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(lunaflow_imgui PUBLIC d3d11 dwmapi)
add_library(lunaflow_gizmo third_party/ImGuizmo/ImGuizmo.cpp)
target_include_directories(lunaflow_gizmo PUBLIC third_party/ImGuizmo)
target_link_libraries(lunaflow_gizmo PUBLIC lunaflow_imgui)

add_library(lunaflow_editor LunaFlow/App/EditorApp.cpp LunaFlow/App/EditorApp.h
  LunaFlow/App/EditorMenus.cpp LunaFlow/App/EditorPanels.cpp LunaFlow/App/EditorViewport.cpp LunaFlow/App/EditorScene.cpp
  LunaFlow/App/EditorParticles.cpp LunaFlow/App/EditorAssistant.cpp LunaFlow/App/EditorConnections.cpp LunaFlow/App/EditorUnity.cpp LunaFlow/App/EditorMcp.cpp LunaFlow/App/EditorFbx.cpp LunaFlow/App/EditorShortcuts.cpp
  LunaFlow/App/UiTheme.cpp LunaFlow/App/UiTheme.h LunaFlow/App/UiFonts.h
  LunaFlow/App/UiKit.cpp LunaFlow/App/UiKit.h LunaFlow/App/EditorRig.cpp
  LunaFlow/App/EditorTimeline.cpp LunaFlow/App/EditorCurves.cpp LunaFlow/App/EditorReview.cpp third_party/lucide/Strokes.inl)
target_link_libraries(lunaflow_editor PUBLIC lunaflow_render lunaflow_imgui lunaflow_gizmo comdlg32 shell32)
add_executable(LunaFlow WIN32 LunaFlow/App/main.cpp LunaFlow/App/LunaFlow.rc LunaFlow/App/Resource.h LunaFlow/README.ko.md LunaFlow/THIRD_PARTY_NOTICES.md LunaFlow/Assets/TeamC_MotionExample.json)
target_link_libraries(LunaFlow PRIVATE lunaflow_editor)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT LunaFlow)
add_executable(LunaFlowDemo WIN32 LunaFlow/App/main.cpp LunaFlow/App/LunaFlow.rc LunaFlow/App/Resource.h)
target_compile_definitions(LunaFlowDemo PRIVATE LUNAFLOW_DEMO=1)
target_link_libraries(LunaFlowDemo PRIVATE lunaflow_editor)
add_custom_target(LunaFlowAssets ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow/Rendering/Shaders" "$<TARGET_FILE_DIR:LunaFlow>/Shaders"
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:LunaFlow>/licenses"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/unity_tools" "$<TARGET_FILE_DIR:LunaFlow>/Unity"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow/Assets/Fonts" "$<TARGET_FILE_DIR:LunaFlow>/Fonts"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Unity/Editor" "$<TARGET_FILE_DIR:LunaFlow>/LunaFlow-Unity/Editor"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Unity/Runtime" "$<TARGET_FILE_DIR:LunaFlow>/LunaFlow-Unity/Runtime"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Unity/Samples~" "$<TARGET_FILE_DIR:LunaFlow>/LunaFlow-Unity/Samples~"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Unity/package.json" "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Unity/README.md" "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Unity/Editor.meta" "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Unity/Runtime.meta" "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Unity/README.md.meta" "$<TARGET_FILE_DIR:LunaFlow>/LunaFlow-Unity"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ImGuizmo/LICENSE" "$<TARGET_FILE_DIR:LunaFlow>/licenses/ImGuizmo.txt"
  COMMAND ${CMAKE_COMMAND} -E copy "${IMGUI_DIR}/LICENSE.txt" "$<TARGET_FILE_DIR:LunaFlow>/licenses/DearImGui.txt"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/third_party/lucide/LICENSE" "$<TARGET_FILE_DIR:LunaFlow>/licenses/Lucide.txt"
  COMMAND ${CMAKE_COMMAND} -E copy "${assimp_SOURCE_DIR}/LICENSE" "$<TARGET_FILE_DIR:LunaFlow>/licenses/Assimp.txt"
  COMMAND ${CMAKE_COMMAND} -E copy "${json_SOURCE_DIR}/LICENSE.MIT" "$<TARGET_FILE_DIR:LunaFlow>/licenses/JSON.txt"
  COMMAND ${CMAKE_COMMAND} -E copy "${assimp_SOURCE_DIR}/contrib/zlib/README" "$<TARGET_FILE_DIR:LunaFlow>/licenses/zlib.txt")
# Native, sibling worker. No cloud SDKs, background service or .NET runtime.
add_library(lunaflow_agent LunaFlow/AgentBridge/ModelApi.cpp LunaFlow/AgentBridge/McpProtocol.cpp)
target_link_libraries(lunaflow_agent PUBLIC lunaflow_core winhttp)
add_executable(LunaFlowAgent LunaFlow/AgentBridge/WorkerMain.cpp LunaFlow/App/LunaFlow.rc)
target_compile_definitions(LunaFlowAgent PRIVATE LUNAFLOW_WORKER=1)
target_link_libraries(LunaFlowAgent PRIVATE lunaflow_agent)
add_dependencies(LunaFlow LunaFlowAssets LunaFlowAgent)
add_dependencies(LunaFlowDemo LunaFlowAssets LunaFlowAgent)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow" PREFIX LunaFlow FILES
  LunaFlow/App/main.cpp LunaFlow/App/EditorApp.cpp)

add_executable(LunaFlowStudioCapture EXCLUDE_FROM_ALL Release/Media/StudioCapture.cpp)
target_link_libraries(LunaFlowStudioCapture PRIVATE lunaflow_editor)
if(MSVC)
  target_compile_options(LunaFlowStudioCapture PRIVATE /utf-8 /W4 /permissive-)
endif()
enable_testing()
add_executable(LunaFlowConnectionTests LunaFlow/Tests/ConnectionTests.cpp)
target_link_libraries(LunaFlowConnectionTests PRIVATE lunaflow_editor lunaflow_agent)
target_compile_definitions(LunaFlowConnectionTests PRIVATE LUNAFLOW_SOURCE_DIR=L"${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow")
add_dependencies(LunaFlowConnectionTests LunaFlowAgent)
add_test(NAME LunaFlow.Connections COMMAND LunaFlowConnectionTests)
set_tests_properties(LunaFlow.Connections PROPERTIES TIMEOUT 90 RESOURCE_LOCK LunaFlowMcp)
add_executable(LunaFlowCourierTests LunaFlow/Tests/CourierTests.cpp)
target_link_libraries(LunaFlowCourierTests PRIVATE lunaflow_render)
target_compile_definitions(LunaFlowCourierTests PRIVATE LUNAFLOW_SOURCE_DIR=L"${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow")
add_custom_target(LunaFlowSamples ALL
  COMMAND $<TARGET_FILE:LunaFlowCourierTests> --write "$<TARGET_FILE_DIR:LunaFlow>/LunaFlow-Unity"
  DEPENDS LunaFlowCourierTests LunaFlowAssets VERBATIM)
add_dependencies(LunaFlowStudioCapture LunaFlowSamples)
add_dependencies(LunaFlow LunaFlowSamples)
add_dependencies(LunaFlowDemo LunaFlowSamples)
add_test(NAME LunaFlow.CourierAndUnity COMMAND LunaFlowCourierTests --test "$<TARGET_FILE_DIR:LunaFlow>/LunaFlow-Unity")
add_executable(LunaFlowTests LunaFlow/Tests/CoreTests.cpp)
target_link_libraries(LunaFlowTests PRIVATE lunaflow_render)
target_compile_definitions(LunaFlowTests PRIVATE LUNAFLOW_SHADER_DIR=L"${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow/Rendering/Shaders"
  LUNAFLOW_SOURCE_DIR=L"${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow" ASSIMP_TEST_MODELS=L"${assimp_SOURCE_DIR}/test/models")
add_test(NAME LunaFlow.CoreAndDX11 COMMAND LunaFlowTests)
add_executable(LunaFlowUiTests LunaFlow/Tests/UiTests.cpp)
target_link_libraries(LunaFlowUiTests PRIVATE lunaflow_editor)
add_dependencies(LunaFlowUiTests LunaFlowAssets)
target_compile_definitions(LunaFlowUiTests PRIVATE LUNAFLOW_SOURCE_DIR=L"${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow")
add_test(NAME LunaFlow.UiLayout COMMAND LunaFlowUiTests)
add_executable(LunaFlowAssetTests LunaFlow/Tests/AssetTests.cpp)
target_link_libraries(LunaFlowAssetTests PRIVATE lunaflow_core)
add_dependencies(LunaFlowAssetTests LunaFlowAssets)
add_test(NAME LunaFlow.DefaultCharacter COMMAND LunaFlowAssetTests)
# Optional local fixture sweep. No additional assets, tools or downloads for a normal build.
add_executable(LunaFlowRigSamples EXCLUDE_FROM_ALL LunaFlow/Tests/RigSamples.cpp)
target_link_libraries(LunaFlowRigSamples PRIVATE lunaflow_core)
add_dependencies(LunaFlowRigSamples LunaFlowAssets)
foreach(t LunaFlowRigSamples LunaFlowAssetTests)
  target_compile_definitions(${t} PRIVATE LUNAFLOW_SOURCE_DIR=L"${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow")
endforeach()
if(MSVC)
  foreach(t LunaFlowConnectionTests LunaFlowCourierTests LunaFlowDemo LunaFlowAgent lunaflow_agent lunaflow_core lunaflow_render lunaflow_imgui lunaflow_editor LunaFlow LunaFlowTests LunaFlowUiTests LunaFlowAssetTests LunaFlowRigSamples)
    target_compile_options(${t} PRIVATE /utf-8 /W4 /permissive-)
  endforeach()
endif()

# Merged feature modules (each keeps its own folder, sources and tests).
include("${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-VFXAgent/VfxAgent.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-Mocap/Mocap.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow-HelpBot/HelpBot.cmake")
if(Python3_Interpreter_FOUND)
  add_test(NAME LunaFlow.Worker COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/LunaFlow/Tests/WorkerTests.py"
    "$<TARGET_FILE:LunaFlowAgent>" "$<TARGET_FILE:LunaFlowConnectionTests>")
  set_tests_properties(LunaFlow.Worker PROPERTIES TIMEOUT 90 RESOURCE_LOCK LunaFlowMcp)
endif()
