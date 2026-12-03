file(GLOB cppfiles ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

# Create target
add_library(PLMPI STATIC ${cppfiles})

# Set common build options
set_khiops_options(PLMPI)

target_include_directories(PLMPI PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PLMPI PUBLIC PLParallelTask base)

# linking with MPI library We use MPI::MPI_CXX to propagate the required include directories, libraries, and compiler
# flags.
if(APPLE)
  # -weak_library makes the following dylib optional at load time; keep it before MPI::MPI_CXX.
  target_link_libraries(PLMPI PUBLIC "-Wl,-weak_library" MPI::MPI_CXX)
else()
  target_link_libraries(PLMPI PUBLIC MPI::MPI_CXX)
endif()
target_compile_definitions(PLMPI PRIVATE MPI_DEV)
