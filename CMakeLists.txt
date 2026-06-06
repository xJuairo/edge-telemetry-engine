cmake_minimum_required(VERSION 3.20)
project(IngestaMasiva CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# 1. Descargar Boost.Asio
FetchContent_Declare(
    asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG        asio-1-30-2 # Versión estable moderna
)
FetchContent_MakeAvailable(asio)

# --- EL PUENTE PARA CROW ---
# Le decimos a Crow exactamente dónde está el Asio que acabamos de descargar
set(ASIO_INCLUDE_DIR "${asio_SOURCE_DIR}/asio/include" CACHE PATH "Asio headers")
# Desactivamos ejemplos y tests de Crow para acelerar tu compilación
set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "Disable examples")
set(CROW_BUILD_TESTS OFF CACHE BOOL "Disable tests")

# 2. Descargar Crow
FetchContent_Declare(
    Crow
    GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
    GIT_TAG        v1.2.0
)
FetchContent_MakeAvailable(Crow)

if(MSVC)
    set(CMAKE_CXX_FLAGS_DEBUG "/Od /Zi /fsanitize=address")
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /arch:AVX2 /GL /DNDEBUG")
else()
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -fsanitize=address,undefined")
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -flto -DNDEBUG")
endif()

add_executable(motor_ingesta src/main.cpp)

# Incluimos la carpeta de headers de Asio
target_include_directories(motor_ingesta PRIVATE ${asio_SOURCE_DIR}/asio/include)

# Definimos ASIO_STANDALONE para todas las plataformas
target_compile_definitions(motor_ingesta PRIVATE ASIO_STANDALONE)

# Solo inyectamos banderas de Windows si estamos compilando en Windows
if(WIN32)
    target_compile_definitions(motor_ingesta PRIVATE _WIN32_WINNT=0x0A00)
endif()

# Vinculamos SOLO Crow (Asio ya está incluido mediante sus headers)
target_link_libraries(motor_ingesta PRIVATE Crow::Crow)
