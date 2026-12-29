# core/io/CMakeLists.txt — Phase B.5 (STL + OBJ + 3MF export)

set(CAD_0_IO_HEADERS
    include/CAD_0/io/stl.hpp
    include/CAD_0/io/obj.hpp
    include/CAD_0/io/threemf.hpp
    include/CAD_0/io/json.hpp
    include/CAD_0/io/native.hpp
    include/CAD_0/io/native_blob.hpp
    include/CAD_0/io/step.hpp
)

set(CAD_0_IO_SOURCES
    src/stl.cpp
    src/stl_load.cpp
    src/obj.cpp
    src/obj_load.cpp
    src/threemf.cpp
    src/json.cpp
    src/native.cpp
    src/native_blob.cpp
    src/step.cpp
)

add_library(CAD_0_io STATIC ${CAD_0_IO_SOURCES} ${CAD_0_IO_HEADERS})

target_include_directories(CAD_0_io
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/core/scene/include
        # G1 unit 3: scene.hpp's public surface now includes the
        # HybridBody landing (geometry/shape_bodies.hpp +
        # brep/extrude.hpp), so the scene layer's public headers
        # require the brep include path too (the same direct-list
        # pattern this target already uses for scene/).
        ${CMAKE_SOURCE_DIR}/core/brep/include
        # G1 unit 4: scene.hpp now includes bridge/sdf_to_brep.hpp (the
        # subtract's operand resolution) — the bridge include path joins
        # the direct list (the unit-3 pattern for brep/).
        ${CMAKE_SOURCE_DIR}/core/bridge/include
    PRIVATE
        ${CMAKE_BINARY_DIR}/include
        ${CMAKE_SOURCE_DIR}/core/math/include
        ${CMAKE_SOURCE_DIR}/core/geometry/include
        ${CMAKE_SOURCE_DIR}/core/sdf/include
)

target_link_libraries(CAD_0_io
    PUBLIC
        CAD_0_sdf
        CAD_0_math
        CAD_0_geometry
        CAD_0_brep
)

target_compile_features(CAD_0_io PUBLIC cxx_std_20)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/include FILES ${CAD_0_IO_HEADERS})

install(TARGETS CAD_0_io ARCHIVE DESTINATION lib LIBRARY DESTINATION lib)
install(DIRECTORY include/CAD_0 DESTINATION include)
