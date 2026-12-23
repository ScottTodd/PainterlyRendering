include(FetchContent)
FetchContent_Declare(tinyobjloader
    GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
    GIT_TAG 2945a967c5303b2c8c14174117c45f3302591150) # v2.0.0rc13

set(TINYOBJLOADER_USE_DOUBLE ON)
FetchContent_MakeAvailable(tinyobjloader)
add_library(PainterlyModelLoading STATIC ObjModel.cpp)
target_include_directories(PainterlyModelLoading PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(PainterlyModelLoading PRIVATE tinyobjloader_double)

if(BUILD_TESTING)
    add_executable(PainterlyModelLoadingTests ObjModelTests.cpp)
    target_link_libraries(PainterlyModelLoadingTests PRIVATE PainterlyModelLoading)
    foreach(model android bunny lamp pool quad sphere teapot watertower)
        add_test(NAME obj-${model}
            COMMAND PainterlyModelLoadingTests "${CMAKE_CURRENT_SOURCE_DIR}/../models/${model}.obj")
    endforeach()
    add_test(NAME obj-fixtures
        COMMAND PainterlyModelLoadingTests --fixtures "${CMAKE_CURRENT_BINARY_DIR}")
endif()
