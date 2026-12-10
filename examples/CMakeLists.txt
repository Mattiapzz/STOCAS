# examples/CMakeLists.txt - mirrors src/ 1:1 by module (CLAUDE.md §1).

add_subdirectory(hello_core)

# out_of_tree_consumer (M10-T3) is deliberately NOT add_subdirectory()'d
# here: it's a genuinely separate CMake project (its own project(), never
# built in-tree) that only ever configures against an INSTALLED copy of
# stocas via find_package(stocas) - see its own CMakeLists.txt's comment.
# Pulling it into this build would both defeat the point (stocas isn't
# installed yet during its own build) and create a nested find_package()
# that can't resolve.
