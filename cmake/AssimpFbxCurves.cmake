# Assimp 6.0.4 writes KeyAttrFlags=0 (a stub) for every animation curve.
# Unity then computes non-finite tangents even for stationary joints. The
# editor bakes a sample at each frame, so the correct FBX interpolation
# flag is linear (0x04). Build the corrected translation unit locally.
# Never modify a shared FetchContent checkout or edit a user's FBX bytes.
function(lunaflow_fbx_curves)
  set(fbx_dir "${assimp_SOURCE_DIR}/code/AssetLib/FBX")
  set(original "${fbx_dir}/FBXExporter.cpp")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${original}")
  file(READ "${original}" code)
  set(stub [[n.AddChild("KeyAttrFlags", std::vector<int32_t>{0});]])
  set(linear [[n.AddChild("KeyAttrFlags", std::vector<int32_t>{4});]])
  string(FIND "${code}" "${stub}" pos)
  if(pos EQUAL -1)
    message(FATAL_ERROR "Review the pinned Assimp FBX curve writer before updating the dependency.")
  endif()
  string(REPLACE "${stub}" "${linear}" code "${code}")
  set(corrected "${CMAKE_CURRENT_BINARY_DIR}/FBXExporterLinear.cpp")
  file(CONFIGURE OUTPUT "${corrected}" CONTENT "${code}" @ONLY)
  set_source_files_properties("${original}" TARGET_DIRECTORY assimp PROPERTIES HEADER_FILE_ONLY TRUE)
  set_source_files_properties("${corrected}" TARGET_DIRECTORY assimp PROPERTIES INCLUDE_DIRECTORIES "${fbx_dir}")
  target_sources(assimp PRIVATE "${corrected}")
endfunction()
lunaflow_fbx_curves()
