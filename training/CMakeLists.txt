cmake_minimum_required(VERSION 3.20)
project(training_cert LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(TCL REQUIRED)
find_package(SQLite3 REQUIRED)

# Tk headers ship beside Tcl on Debian/Ubuntu (tcl8.6/).
find_path(TK_INCLUDE_PATH tk.h
  HINTS ${TCL_INCLUDE_PATH} /usr/include/tcl8.6 /usr/include
  REQUIRED)
find_library(TK_LIBRARY NAMES tk8.6 tk REQUIRED)

add_library(train_core
  src/infra/sqlite_connection.cpp
  src/infra/sqlite_schema_migrator.cpp
  src/infra/sqlite_repositories.cpp
  src/infra/three_year_seeder.cpp
  src/app/catalog_service.cpp
  src/app/composition_root.cpp
  src/presentation/tcl_bridge.cpp
)
target_include_directories(train_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${TCL_INCLUDE_PATH}
  ${TK_INCLUDE_PATH}
)
target_link_libraries(train_core PUBLIC
  SQLite::SQLite3
  ${TCL_LIBRARY}
  ${TK_LIBRARY}
)

add_executable(train_seed src/seed_main.cpp)
target_link_libraries(train_seed PRIVATE train_core)

add_executable(train_app src/app_main.cpp)
target_link_libraries(train_app PRIVATE train_core)

add_executable(train_test_seed tests/test_seed_counts.cpp)
target_link_libraries(train_test_seed PRIVATE train_core)

enable_testing()
add_test(NAME solid_seed_counts COMMAND train_test_seed)
