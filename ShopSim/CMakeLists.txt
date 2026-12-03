cmake_minimum_required(VERSION 3.16)
project(ShopSim CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Сборки:
#   ПК (Windows / Linux)            - обычный cmake, OpenGL 3.3
#   Android (см. android/build_apk.sh) - toolchain из NDK, OpenGL ES 3.0, получается libshopsim.so
#   -DSHOPSIM_GLES3=ON                - ПК-сборка с OpenGL ES 3.0: проверка "телефонной" графики без телефона
option(SHOPSIM_GLES3 "Сборка для ПК с OpenGL ES 3.0 (проверка графики телефона)" OFF)

# --- raylib (лежит в third_party, собирается вместе с игрой, статически)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
if(ANDROID)
  set(PLATFORM "Android" CACHE STRING "" FORCE)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
elseif(SHOPSIM_GLES3)
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
endif()
# шаг 5.37: исходники raylib хранятся архивом third_party/raylib.tar.xz (так проект занимает на 9 МБ меньше);
# при первой сборке архив распаковывается рядом
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/raylib/CMakeLists.txt")
  message(STATUS "Распаковка third_party/raylib.tar.xz")
  execute_process(COMMAND ${CMAKE_COMMAND} -E tar xf "${CMAKE_CURRENT_SOURCE_DIR}/third_party/raylib.tar.xz"
                  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/third_party" RESULT_VARIABLE RAYLIB_UNPACK)
  if(NOT RAYLIB_UNPACK EQUAL 0)
    message(FATAL_ERROR "Не удалось распаковать third_party/raylib.tar.xz")
  endif()
endif()
add_subdirectory(third_party/raylib EXCLUDE_FROM_ALL)

set(SHOPSIM_SRC
  src/main.cpp
  src/city.cpp
  src/worldgen.cpp src/models.cpp src/shop.cpp src/shop_items.cpp src/shop_sim.cpp src/shop_delivery.cpp src/shop_econ.cpp src/shop_finish.cpp src/shop_cook.cpp src/shop_plan.cpp src/shop_net.cpp src/people.cpp src/traffic.cpp
  src/net.cpp src/voice.cpp src/plat.cpp src/env.cpp src/jobs.cpp src/hall.cpp src/snow.cpp src/snd.cpp src/life.cpp src/car.cpp src/cabin.cpp src/airport.cpp src/island.cpp src/swiss.cpp src/chongqing.cpp src/hw.cpp src/homes.cpp src/berlin.cpp src/beijing.cpp
)
if(ANDROID)
  # на Android игра - это библиотека, которую загружает системная NativeActivity
  add_library(ShopSim SHARED ${SHOPSIM_SRC})
  set_target_properties(ShopSim PROPERTIES OUTPUT_NAME shopsim)
  target_include_directories(ShopSim PRIVATE ${ANDROID_NDK}/sources/android/native_app_glue)
  target_compile_definitions(ShopSim PRIVATE PLATFORM_ANDROID SHOPSIM_GLES)
  # -u ...: точка входа лежит в статической raylib, без этого ключа компоновщик её выбросит
  # max-page-size: страницы памяти 16 КБ на новых телефонах (Android 15+)
  target_link_options(ShopSim PRIVATE -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384 -Wl,--gc-sections -Wl,--no-undefined)
  target_link_libraries(ShopSim PRIVATE raylib log android EGL GLESv3 OpenSLES m)
else()
  add_executable(ShopSim ${SHOPSIM_SRC})
  target_link_libraries(ShopSim PRIVATE raylib)
  if(SHOPSIM_GLES3)
    target_compile_definitions(ShopSim PRIVATE SHOPSIM_GLES)
    target_link_libraries(ShopSim PRIVATE GLESv2 EGL)
  endif()
endif()
target_include_directories(ShopSim PRIVATE src third_party/earcut)

if(MSVC)
  target_compile_options(ShopSim PRIVATE /utf-8 /W3)
  set_target_properties(ShopSim PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
else()
  target_compile_options(ShopSim PRIVATE -Wall -Wno-misleading-indentation)
endif()
if(WIN32)
  target_link_libraries(ShopSim PRIVATE ws2_32)      # шаг 5.56: сеть (UDP)
endif()
if(MINGW)
  # один самодостаточный exe без консольного окна и без внешних dll
  target_link_options(ShopSim PRIVATE -static -static-libgcc -static-libstdc++ -mwindows -s)   # шаг 5.74: -s - без таблицы символов (exe легче на 2,3 МБ)
endif()

if(NOT ANDROID)
# готовая сборка: <build>/game/ShopSim(.exe) + assets рядом
set_target_properties(ShopSim PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/game")
add_custom_command(TARGET ShopSim POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:ShopSim>/assets")
endif()
