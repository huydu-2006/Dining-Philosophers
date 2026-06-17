cmake_minimum_required(VERSION 3.10)
project(Dining_Philosophers C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_compile_options(-Wall -Wextra)

include_directories(src)

add_executable(naive              src/naive.c src/util/configuration.c)
add_executable(arbitrator         src/arbitrator.c src/util/configuration.c)
add_executable(resource_hierarchy src/resource_hierarchy.c src/util/configuration.c)
add_executable(tanenbaum          src/tanenbaum.c src/util/configuration.c)

target_link_libraries(naive              pthread)
target_link_libraries(arbitrator         pthread)
target_link_libraries(resource_hierarchy pthread)
target_link_libraries(tanenbaum          pthread)
